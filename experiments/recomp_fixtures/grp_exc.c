// Fixture group: structured exception handling (software and hardware
// exceptions, MSVC-style unwind-and-resume, handler chains) and
// cross-module calls (dynamic loading, callbacks both ways, exported
// data, objects whose vtables live in another module). Original code.
#include "seh_x86.h"

static uint32_t g_log[16], g_nlog;
static uint32_t g_code, g_flags, g_nparams, g_info0, g_info1, g_addr_in_image, g_unwind_calls;
static void logv(uint32_t v) { if (g_nlog < 16) g_log[g_nlog++] = v; }

__attribute__((naked, used)) void resume_to(void) { __asm__ volatile("jmp *%eax"); }

static void record(const exrec* er) {
  g_code = er->code; g_flags = er->flags; g_nparams = er->nparams;
  g_info0 = er->nparams > 0 ? er->info[0] : 0;  // unused slots are garbage
  g_info1 = er->nparams > 1 ? er->info[1] : 0;
  g_addr_in_image = (uint32_t)(uintptr_t)er->address >= 0x400000u && (uint32_t)(uintptr_t)er->address < 0x500000u;
}
// MSVC-style handler: unwind to this frame, then continue at f->resume
// with the frame's esp/ebp restored (what __except_handler3 does).
static NOINLINE int __attribute__((cdecl)) h_msvc(exrec* er, frame* f, void* ctx, void* disp) {
  (void)ctx; (void)disp;
  if (er->flags & 6) { g_unwind_calls++; return 1; }  // unwinding or exit-unwind
  record(er);
  seh_unwind_resume(er, f);
  return 0;
}
// Cleanup-style handler (__finally): counts its call during unwinding only.
static NOINLINE int __attribute__((cdecl)) h_cleanup(exrec* er, frame* f, void* ctx, void* disp) {
  (void)f; (void)ctx; (void)disp;
  if (er->flags & 6) logv(0xC1EA0000u + g_unwind_calls);
  else logv(0xC1EA1111u);
  return 1;
}
// Search-then-continue handlers for the chain-order test.
static NOINLINE int __attribute__((cdecl)) h_search(exrec* er, frame* f, void* ctx, void* disp) {
  (void)f; (void)ctx; (void)disp; (void)er;
  logv(0x5EA0);
  return 1;
}
static NOINLINE int __attribute__((cdecl)) h_continue(exrec* er, frame* f, void* ctx, void* disp) {
  (void)f; (void)disp;
  record(er);
  logv(0xC0C0);
  *(uint32_t*)((char*)ctx + 0xA4) = 0x5555AAAAu;  // CONTEXT.Ebx
  return 0;                                       // ExceptionContinueExecution
}

// Raises through RaiseException with EBX = 0; returns EBX afterwards.
__attribute__((naked)) NOINLINE uint32_t raise_ebx(uint32_t code, const uint32_t* args) {
  __asm__ volatile(
      "pushl %ebx\n\t"
      "xorl %ebx,%ebx\n\t"
      "pushl 12(%esp)\n\t"  // args
      "pushl $2\n\t"
      "pushl $0\n\t"
      "pushl 20(%esp)\n\t"  // code (shifted by three pushes + saved ebx)
      "call _RaiseException@16\n\t"
      "movl %ebx,%eax\n\t"
      "popl %ebx\n\t"
      "ret");
}
static NOINLINE int32_t divide(int32_t a, int32_t b) {
  int32_t q;
  __asm__ volatile("cltd; idivl %2" : "=a"(q) : "a"(a), "r"(b) : "edx", "cc");
  return q;
}
static NOINLINE uint32_t touch(volatile uint32_t* p, int write) {
  if (write) { *p = 0x1234; return 0; }
  return *p;
}

// #DE handler that continues: mode 0 fixes ECX so the instruction runs again,
// mode 1 sets EAX and skips the 2-byte `div %ecx` (CONTEXT.Eax/Ecx/Eip).
static int g_de_mode;
static NOINLINE int __attribute__((cdecl)) h_de(exrec* er, frame* f, void* ctx, void* disp) {
  (void)f; (void)disp;
  record(er);
  if (g_de_mode == 0) {
    *(uint32_t*)((char*)ctx + 0xAC) = 5;
  } else {
    *(uint32_t*)((char*)ctx + 0xB0) = 0x77;
    *(uint32_t*)((char*)ctx + 0xB8) += 2;
  }
  return 0;
}
static NOINLINE uint32_t divide_u(uint32_t a, uint32_t b) {
  __asm__ volatile("xorl %%edx,%%edx; divl %%ecx" : "+a"(a) : "c"(b) : "edx", "cc");
  return a;
}

static volatile int g_never;  // keeps `goto *` (and so the label) alive
static void clear(void) {
  g_code = g_flags = g_nparams = g_info0 = g_info1 = g_addr_in_image = g_unwind_calls = 0;
  g_nlog = 0;
}
static const char* g_tag;  // survives register loss across a resume
static void report(const char* tag, uint32_t status) {
  char name[40];
  int n = 0;
  for (const char* s = "seh_"; *s;) name[n++] = *s++;
  for (const char* s = tag; *s;) name[n++] = *s++;
  name[n] = 0;
  emit(name, status, ((uint64_t)g_code << 32) | g_nparams, 16);
  emit(name, 1, ((uint64_t)g_info0 << 32) | g_info1, 16);
  emit(name, 2, ((uint64_t)g_flags << 32) | g_unwind_calls, 16);
  emit(name, 3, ((uint64_t)g_nlog << 32) | (g_nlog ? g_log[0] : 0), 16);
  emit(name, 4, g_nlog > 1 ? g_log[1] : 0, 8);
  emit(name, 5, g_addr_in_image, 2);
}

static NOINLINE void case_soft_continue(void) {
  frame f;
  static const uint32_t args[2] = {7, 9};
  clear();
  install(&f, h_continue, 0);
  uint32_t ebx = raise_ebx(0xE0001234u, args);
  set_fs0(f.prev);
  report("soft_continue", ebx);
}
static NOINLINE void case_chain(void) {
  frame outer, inner;
  static const uint32_t args[2] = {1, 2};
  clear();
  install(&outer, h_continue, 0);
  install(&inner, h_search, 0);
  uint32_t ebx = raise_ebx(0xE0002222u, args);
  set_fs0(outer.prev);
  report("chain_order", ebx);
}
typedef int32_t (*fault_fn)(int, volatile int32_t*, int32_t);
static fault_fn dll_fault(void) {
  return (fault_fn)GetProcAddress(LoadLibraryA("regdll_a.dll"), "a_fault");
}
// try/except with a hardware or software fault, resumed after unwinding.
static NOINLINE void case_resume(const char* tag, int what) {
  frame f, mid;
  volatile uint32_t status = 0;
  clear();
  g_tag = tag;
  install(&f, h_msvc, &&recovered);
  if (g_never) goto *f.resume;  // makes `recovered` an indirect-branch target
  if (what == 3) install(&mid, h_cleanup, 0);  // a __finally between raise and except
  if (what == 0) status = divide(100, 0);
  else if (what == 1) status = touch((volatile uint32_t*)0x10, 0);
  else if (what == 2) status = touch((volatile uint32_t*)0x20, 1);
  else if (what == 3) { static const uint32_t a[2] = {3, 4}; raise_ebx(0xE0003333u, a); }
  else if (what == 4) status = divide((int32_t)0x80000000, -1);
  else if (what == 5) status = dll_fault()(0, 0, 0);
  else if (what == 6) status = dll_fault()(1, (volatile int32_t*)0x10, 1);
  set_fs0(f.prev);
  report(g_tag, 0xFFFF);  // no exception: the code ran to completion
  return;
recovered:
  set_fs0(f.prev);
  report(g_tag, 0xEE);
}

// A handled #DE resumes: re-executing the div (mode 0) or skipping it (1).
static NOINLINE void case_de_continue(const char* tag, int mode) {
  frame f;
  clear();
  g_de_mode = mode;
  install(&f, h_de, 0);
  uint32_t q = divide_u(100, 0);
  set_fs0(f.prev);
  report(tag, q);
}

// ----------------------------------------------------------------- xmod
typedef int32_t (WINAPI_* cb_fn)(int32_t);
typedef int32_t (*apply_fn)(cb_fn, int32_t);
typedef int32_t (*chain_fn)(int32_t);
typedef struct { int32_t (WINAPI_* run)(void* self, cb_fn cb, int32_t x); int32_t magic; } xobj_vt;
typedef struct { const xobj_vt* vt; int32_t state; } xobj;
typedef int32_t* (*data_fn)(void);
static int32_t g_exe_data = 100;
static int32_t WINAPI_ exe_cb(int32_t x) { g_exe_data += x; return x * 3 + 1; }
static int32_t WINAPI_ exe_cb_nested(int32_t x) {
  void* a = LoadLibraryA("regdll_a.dll");
  return ((apply_fn)GetProcAddress(a, "a_apply"))(exe_cb, x + 1) + 1000;
}

// An exe object with two interfaces (second one adjusts `this`), called from
// the DLL through both interface pointers.
typedef struct iface { const struct ivt* vt; } iface;
struct ivt { int32_t (WINAPI_* add)(iface*, int32_t); int32_t (WINAPI_* get)(iface*); };
typedef struct { const struct ivt* vt1; const struct ivt* vt2; int32_t a, b; } comobj;
static int32_t WINAPI_ i1_add(iface* s, int32_t x) { comobj* o = (comobj*)s; o->a += x; return o->a; }
static int32_t WINAPI_ i1_get(iface* s) { return ((comobj*)s)->a; }
static int32_t WINAPI_ i2_add(iface* s, int32_t x) { comobj* o = (comobj*)((char*)s - 4); o->b += 2 * x; return o->b; }
static int32_t WINAPI_ i2_get(iface* s) { return ((comobj*)((char*)s - 4))->b + ((comobj*)((char*)s - 4))->a; }
static const struct ivt kVt1 = {i1_add, i1_get}, kVt2 = {i2_add, i2_get};

void run_xmod(void) {
  void* a = LoadLibraryA("regdll_a.dll");
  emit("xmod_load_a", 0, a != 0, 2);
  void* a2 = LoadLibraryA("regdll_a.dll");
  emit("xmod_load_twice_same", 0, a == a2, 2);
  apply_fn apply = (apply_fn)GetProcAddress(a, "a_apply");
  emit("xmod_getproc_nonnull", 0, apply != 0, 2);
  emit("xmod_getproc_missing", 0, GetProcAddress(a, "no_such_export") == 0, 2);
  for (int i = 0; i < 4; i++) emit("xmod_callback_exe_dll_exe", i, (uint32_t)apply(exe_cb, i * 7), 8);
  emit("xmod_exe_data_after_cb", 0, (uint32_t)g_exe_data, 8);
  emit("xmod_nested_reentry", 0, (uint32_t)apply(exe_cb_nested, 5), 8);
  emit("xmod_exe_data_after_nested", 0, (uint32_t)g_exe_data, 8);
  chain_fn chain = (chain_fn)GetProcAddress(a, "a_chain");
  for (int i = 0; i < 3; i++) emit("xmod_a_calls_b_dynamic", i, (uint32_t)chain(i + 10), 8);
  int32_t* attach = (int32_t*)GetProcAddress(a, "a_attach_count");
  emit("xmod_dllmain_attach_a", 0, (uint32_t)*attach, 8);
  data_fn dp = (data_fn)GetProcAddress(a, "a_data_ptr");
  int32_t* d = dp();
  *d = 777;  // exe writes into the DLL's data through its exported pointer
  emit("xmod_dll_data_written_by_exe", 0, (uint32_t)((int32_t(*)(void))GetProcAddress(a, "a_read_data"))(), 8);
  void* b = LoadLibraryA("regdll_b.dll");
  xobj* o = ((xobj * (*)(void)) GetProcAddress(b, "b_make_obj"))();
  emit("xmod_obj_vtable_in_dll", 0, (uint32_t)o->vt->run(o, exe_cb, 4), 8);
  emit("xmod_obj_state", 0, (uint32_t)o->state, 8);
  emit("xmod_obj_magic", 0, (uint32_t)o->vt->magic, 8);
  int32_t* bat = (int32_t*)GetProcAddress(b, "b_attach_count");
  emit("xmod_dllmain_attach_b", 0, (uint32_t)*bat, 8);
  typedef int32_t (*use_fn)(iface*, int32_t);
  use_fn use = (use_fn)GetProcAddress(a, "a_use_iface");
  comobj co = {&kVt1, &kVt2, 1, 10};
  emit("xmod_dll_calls_iface1", 0, (uint32_t)use((iface*)&co, 4), 8);
  emit("xmod_dll_calls_iface2", 0, (uint32_t)use((iface*)&co.vt2, 3), 8);
  emit("xmod_iface_state", 0, ((uint64_t)(uint32_t)co.a << 32) | (uint32_t)co.b, 16);
  emit("xmod_exe_data_final", 0, (uint32_t)g_exe_data, 8);
}

void run_seh(void) {
  case_soft_continue();
  case_chain();
  case_resume("div_zero", 0);
  case_resume("av_read", 1);
  case_resume("av_write", 2);
  case_resume("soft_unwind_cleanup", 3);
  case_resume("div_overflow", 4);
  case_de_continue("div_retry", 0);
  case_de_continue("div_skip", 1);
  case_resume("dll_div_zero", 5);  // fault in a DLL, handler in the exe
  case_resume("dll_av_read", 6);
}
