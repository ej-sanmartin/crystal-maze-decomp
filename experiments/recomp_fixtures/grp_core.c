// Fixture groups: absolute addresses, guest memory, aliasing, function
// pointers, virtual dispatch and COM-style interfaces. Original code.
#include "rt.h"

// ------------------------------------------------------------------ abs
// Data with absolute addresses baked into the code and into other data
// (the image is linked without relocations).
static const uint32_t g_tab[16] = {3, 1, 4, 1, 5, 9, 2, 6, 5, 3, 5, 8, 9, 7, 9, 3};
static int32_t g_vals[8] = {10, 20, 30, 40, 50, 60, 70, 80};
static int32_t* g_ptrs[8] = {&g_vals[7], &g_vals[6], &g_vals[5], &g_vals[4],
                             &g_vals[3], &g_vals[2], &g_vals[1], &g_vals[0]};
static int32_t** g_pp = g_ptrs;
static const char* const g_names[4] = {"alpha", "be", "gamma-ray", ""};

static NOINLINE int32_t abs_switch(int32_t x) {
  switch (x) {  // dense: compiled to a jump table of absolute addresses
    case 0: return 11;
    case 1: return 23;
    case 2: return x * 31;
    case 3: return 47;
    case 4: return x ^ 0x55;
    case 5: return 101;
    case 6: return -6;
    case 7: return 7 << 4;
    case 8: return 880;
    case 9: return x + 90;
    case 10: return 1010;
    case 11: return 1111;
    default: return -1;
  }
}
static NOINLINE int32_t abs_strlen(const char* s) {
  int32_t n = 0;
  while (s[n]) n++;
  return n;
}
// A jump table bounded by a register loaded as MSVC's size optimisation
// does it, `push imm; pop reg`, as zlib's inflate is compiled.
static __attribute__((naked, noinline)) int32_t bound_switch(int32_t x) {
  __asm__(
      "push %edi\n push $3\n pop %edi\n mov 8(%esp),%eax\n"
      " cmp %edi,%eax\n ja 4f\n jmp *5f(,%eax,4)\n"
      "0: mov $10,%eax\n pop %edi\n ret\n"
      "1: mov $20,%eax\n pop %edi\n ret\n"
      "2: mov $30,%eax\n pop %edi\n ret\n"
      "3: mov $40,%eax\n pop %edi\n ret\n"
      "4: mov $-1,%eax\n pop %edi\n ret\n"
      ".p2align 2\n5: .long 0b, 1b, 2b, 3b\n");
}

// A two-level switch whose byte index is loaded with `xor; mov cl`.
static __attribute__((naked, noinline)) int32_t byte_switch(int32_t x) {
  __asm__(
      "mov 4(%esp),%eax\n cmp $5,%eax\n ja 2f\n xor %ecx,%ecx\n"
      " movb 4f(%eax),%cl\n jmp *3f(,%ecx,4)\n"
      "0: mov $7,%eax\n ret\n"
      "1: mov $8,%eax\n ret\n"
      "2: mov $-1,%eax\n ret\n"
      ".p2align 2\n3: .long 0b, 1b, 2b\n"
      "4: .byte 0, 1, 2, 2, 1, 0\n");
}

// A switch whose bound is checked in memory, then loaded for the jump, as
// unoptimised Visual C++ does.
static __attribute__((naked, noinline)) int32_t memory_switch(int32_t x) {
  __asm__(
      "push 4(%esp)\n cmpl $2,(%esp)\n ja 2f\n mov (%esp),%edx\n"
      " jmp *3f(,%edx,4)\n"
      "0: mov $7,%eax\n pop %ecx\n ret\n"
      "1: mov $8,%eax\n pop %ecx\n ret\n"
      "2: mov $-1,%eax\n pop %ecx\n ret\n"
      ".p2align 2\n3: .long 0b, 1b, 0b\n");
}

static void run_abs(void) {
  for (int i = 0; i < 5; i++)
    emit("abs_bound_switch", i, (uint32_t)bound_switch(i), 8);
  for (int i = 0; i < 7; i++)
    emit("abs_byte_switch", i, (uint32_t)byte_switch(i), 8);
  for (int i = 0; i < 5; i++)
    emit("abs_memory_switch", i, (uint32_t)memory_switch(i), 8);
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum = sum * 31 + g_tab[i];
  emit("abs_tab_hash", 16, sum, 8);
  emit("abs_tab_addr", 0, (uint32_t)(uintptr_t)&g_tab[0], 8);
  emit("abs_vals_addr", 0, (uint32_t)(uintptr_t)&g_vals[0], 8);
  for (int i = 0; i < 8; i++) emit("abs_ptr_chain", i, (uint32_t)**(g_pp + i), 8);
  g_vals[3] = 4242;  // writes are visible through the pointer table
  emit("abs_ptr_after_write", 0, (uint32_t)*g_ptrs[4], 8);
  for (int i = -1; i <= 12; i++) emit("abs_switch", (uint32_t)i, (uint32_t)abs_switch(i), 8);
  for (int i = 0; i < 4; i++) emit("abs_strlen", i, (uint32_t)abs_strlen(g_names[i]), 8);
  emit("abs_str_addr", 0, (uint32_t)(uintptr_t)g_names[2], 8);
}

// ------------------------------------------------------------------ mem
// Guest-to-host translation: dynamic allocations, unaligned and
// page-straddling accesses, string instructions, pointer arithmetic.
static NOINLINE uint32_t rd32u(const uint8_t* p) { return *(const uint32_t*)p; }
static NOINLINE uint64_t rd64u(const uint8_t* p) { return *(const uint64_t*)p; }
static void run_mem(void) {
  uint8_t* p = (uint8_t*)VirtualAlloc(0, 0x10000, 0x3000, 4);
  emit("mem_alloc_nonnull", 0, p != 0, 2);
  emit("mem_alloc_low2g", 0, (uint32_t)(uintptr_t)p < 0x80000000u, 2);
  emit("mem_alloc_aligned64k", 0, ((uintptr_t)p & 0xFFFF) == 0, 2);
  for (uint32_t i = 0; i < 0x10000; i++) p[i] = (uint8_t)(i * 7 + (i >> 8));
  emit("mem_fill_hash", 0, fnv(p, 0x10000), 16);
  emit("mem_unaligned32_page", 0, rd32u(p + 0xFFE), 8);
  emit("mem_unaligned64_page", 0, rd64u(p + 0xFFD), 16);
  emit("mem_unaligned32_odd", 0, rd32u(p + 0x2001), 8);
  *(uint16_t*)(p + 0x3FFF) = 0xBEEF;  // store across a page boundary
  emit("mem_store16_page", 0, rd32u(p + 0x3FFC), 8);
  *(uint64_t*)(p + 0x5FFC) = 0x0123456789ABCDEFull;
  emit("mem_store64_page", 0, rd64u(p + 0x5FFC), 16);
  emit("mem_ptr_diff", 0, (uint32_t)((p + 0x1234) - (p + 0x10)), 8);
  emit("mem_ptr_neg_index", 0, p[0x100 - 3], 2);
  int32_t* ip = (int32_t*)(p + 0x4000);
  for (int i = 0; i < 64; i++) ip[i] = i * 100 - 3000;
  emit("mem_scaled_idx", 0, (uint32_t)(ip[17] + ip[-1 + 40]), 8);
  uint32_t as_int = (uint32_t)(uintptr_t)(p + 0x4000);
  emit("mem_ptr_roundtrip", 0, *(int32_t*)(uintptr_t)(as_int + 8), 8);
  // String instructions: forward, backward (DF=1), fill, scan and compare.
  uint8_t* d = p + 0x8000;
  void* esi_ = p + 0x40; void* edi_ = d; uint32_t ecx_ = 100;
  __asm__ volatile("cld; rep movsb" : "+S"(esi_), "+D"(edi_), "+c"(ecx_) : : "memory");
  emit("mem_rep_movsb", 0, fnv(d, 100), 16);
  esi_ = p + 0x40 + 99; edi_ = d + 0x100 + 99; ecx_ = 100;
  __asm__ volatile("std; rep movsb; cld" : "+S"(esi_), "+D"(edi_), "+c"(ecx_) : : "memory");
  emit("mem_rep_movsb_back", 0, fnv(d + 0x100, 100), 16);
  edi_ = d + 0x200; ecx_ = 33; uint32_t eax_ = 0xA5A5A5A5u;
  __asm__ volatile("cld; rep stosl" : "+D"(edi_), "+c"(ecx_) : "a"(eax_) : "memory");
  emit("mem_rep_stosd", 0, fnv(d + 0x200, 132), 16);
  d[0x300 + 40] = 0x77;
  edi_ = d + 0x300; ecx_ = 100; eax_ = 0x77;
  __asm__ volatile("cld; repne scasb" : "+D"(edi_), "+c"(ecx_) : "a"(eax_) : "cc");
  emit("mem_repne_scasb", 0, (uint32_t)((uint8_t*)edi_ - (d + 0x300)), 8);
  esi_ = p + 0x100; edi_ = p + 0x100; ecx_ = 50; uint32_t z;
  __asm__ volatile("cld; repe cmpsb; setz %b0" : "=q"(z), "+S"(esi_), "+D"(edi_), "+c"(ecx_) : : "cc");
  emit("mem_repe_cmpsb_equal", 0, z, 2);
  uint32_t* big = (uint32_t*)VirtualAlloc(0, 0x400000, 0x3000, 4);  // 4 MiB
  big[0] = 1; big[0x100000 - 1] = 2;
  emit("mem_big_alloc_ends", 0, big[0] + big[0xFFFFF], 8);
}

// ---------------------------------------------------------------- alias
static NOINLINE float pun_f(uint32_t u) { return *(float*)&u; }
static NOINLINE uint32_t pun_u(float f) { return *(uint32_t*)&f; }
static NOINLINE void copy_fwd(uint8_t* d, const uint8_t* s, int n) {
  for (int i = 0; i < n; i++) d[i] = s[i];
}
static NOINLINE void copy_back(uint8_t* d, const uint8_t* s, int n) {
  for (int i = n - 1; i >= 0; i--) d[i] = s[i];
}
static void run_alias(void) {
  static uint8_t buf[64];
  for (int i = 0; i < 64; i++) buf[i] = (uint8_t)(i + 1);
  emit("alias_f2u", 0, pun_u(1.5f), 8);
  emit("alias_u2f", 0, pun_u(pun_f(0x40490fdbu) * 2.0f), 8);
  *(uint32_t*)(buf + 8) = 0x11223344u;
  emit("alias_u32_then_u8", 0, buf[8] | (buf[9] << 8) | (buf[10] << 16) | ((uint32_t)buf[11] << 24), 8);
  buf[13] = 0xFF;  // byte store into the middle of a previously stored dword
  emit("alias_byte_in_dword", 0, *(uint32_t*)(buf + 12), 8);
  copy_fwd(buf + 4, buf, 16);   // overlapping, forward: smears the head
  emit("alias_overlap_fwd", 0, fnv(buf, 32), 16);
  for (int i = 0; i < 64; i++) buf[i] = (uint8_t)(i + 1);
  copy_back(buf + 4, buf, 16);  // overlapping, backward: a true memmove
  emit("alias_overlap_back", 0, fnv(buf, 32), 16);
  uint32_t r;
  __asm__ volatile(
      "movl $0x12345678, %%eax\n\t"
      "movb $0xAB, %%ah\n\t"
      "xorl %%ecx, %%ecx\n\t"  // the upper half would be undefined
      "movw $0xCDEF, %%cx\n\t"
      "movzbl %%ah, %%edx\n\t"
      "xorl %%ecx, %%eax\n\t"
      "addl %%edx, %%eax\n\t"
      : "=a"(r) : : "ecx", "edx", "cc");
  emit("alias_partial_regs", 0, r, 8);
  volatile int32_t a = 5;
  volatile int32_t* pa = &a;
  volatile int32_t* pb = &a;
  *pa = 7;
  *pb = *pa + 1;
  emit("alias_two_ptrs_same", 0, (uint32_t)a, 8);
}

// ---------------------------------------------------------------- fptr
typedef int32_t (*cdecl_fn)(int32_t, int32_t);
typedef int32_t(WINAPI_* std_fn)(int32_t, int32_t);
static NOINLINE int32_t f_add(int32_t a, int32_t b) { return a + b; }
static NOINLINE int32_t f_sub(int32_t a, int32_t b) { return a - b; }
static NOINLINE int32_t f_mul(int32_t a, int32_t b) { return a * b; }
static NOINLINE int32_t f_xor(int32_t a, int32_t b) { return a ^ b; }
static NOINLINE int32_t WINAPI_ f_std(int32_t a, int32_t b) { return a * 3 - b; }
static cdecl_fn g_fns[4] = {f_add, f_sub, f_mul, f_xor};
static NOINLINE cdecl_fn pick(int i) { return g_fns[i & 3]; }
static NOINLINE int32_t tail_jump(cdecl_fn f, int32_t a, int32_t b) { return f(a, b); }
static NOINLINE int cmp_desc(const void* a, const void* b) { return *(const int32_t*)b - *(const int32_t*)a; }
static NOINLINE void sort_cb(int32_t* v, int n, int (*cmp)(const void*, const void*)) {
  for (int i = 1; i < n; i++)  // insertion sort driven by the callback
    for (int j = i; j > 0 && cmp(&v[j - 1], &v[j]) > 0; j--) {
      int32_t t = v[j]; v[j] = v[j - 1]; v[j - 1] = t;
    }
}
static void run_fptr(void) {
  for (int i = 0; i < 8; i++) emit("fptr_table", i, (uint32_t)g_fns[i & 3](i * 5 + 1, 3), 8);
  for (int i = 0; i < 4; i++) emit("fptr_returned", i, (uint32_t)pick(i)(100, i + 1), 8);
  std_fn sf = f_std;
  emit("fptr_stdcall", 0, (uint32_t)sf(9, 4), 8);
  for (int i = 0; i < 4; i++) emit("fptr_tail", i, (uint32_t)tail_jump(g_fns[i], 12, 5), 8);
  int32_t v[16];
  uint32_t s = 99;
  for (int i = 0; i < 16; i++) v[i] = (int32_t)(lcg(&s) >> 20) - 2048;
  sort_cb(v, 16, cmp_desc);
  emit("fptr_sort_callback", 0, fnv(v, sizeof v), 16);
  emit("fptr_addr_compare", 0, (uint32_t)((void*)g_fns[0] == (void*)f_add), 2);
}

// ----------------------------------------------------------------- virt
// C++-style objects: vptr in the first word, thiscall (this in ECX),
// a second base with an adjusting thunk, and a COM-style stdcall interface.
#define THISCALL __attribute__((thiscall))
typedef struct shape shape;
typedef struct { int32_t (THISCALL* area)(shape*); int32_t (THISCALL* scale)(shape*, int32_t); } shape_vt;
struct shape { const shape_vt* vt; int32_t w, h; };
static NOINLINE int32_t THISCALL rect_area(shape* s) { return s->w * s->h; }
static NOINLINE int32_t THISCALL tri_area(shape* s) { return s->w * s->h / 2; }
static NOINLINE int32_t THISCALL any_scale(shape* s, int32_t k) { s->w *= k; s->h *= k; return s->vt->area(s); }
static const shape_vt rect_vt = {rect_area, any_scale}, tri_vt = {tri_area, any_scale};

typedef struct multi multi;
typedef struct { int32_t (THISCALL* id)(void*); } named_vt;
struct multi { const shape_vt* vt; int32_t w, h; const named_vt* nvt; int32_t tag; };
static NOINLINE int32_t THISCALL multi_id(multi* m) { return m->tag * 1000 + m->w; }
static NOINLINE int32_t THISCALL multi_id_thunk(void* second_base) { return multi_id((multi*)((char*)second_base - 12)); }
static const named_vt multi_nvt = {multi_id_thunk};

typedef struct IVal IVal;
typedef struct { int32_t (WINAPI_* QueryInterface)(IVal*, uint32_t, void**); uint32_t (WINAPI_* AddRef)(IVal*);
                 uint32_t (WINAPI_* Release)(IVal*); int32_t (WINAPI_* Get)(IVal*, int32_t); } IValVt;
struct IVal { const IValVt* vt; uint32_t refs; int32_t base; };
static int32_t WINAPI_ iv_qi(IVal* t, uint32_t iid, void** out) { if (iid == 0x1234) { *out = t; t->vt->AddRef(t); return 0; } *out = 0; return (int32_t)0x80004002; }
static uint32_t WINAPI_ iv_addref(IVal* t) { return ++t->refs; }
static uint32_t WINAPI_ iv_release(IVal* t) { return --t->refs; }
static int32_t WINAPI_ iv_get(IVal* t, int32_t k) { return t->base + k; }
static const IValVt ival_vt = {iv_qi, iv_addref, iv_release, iv_get};
static void run_virt(void) {
  shape r = {&rect_vt, 6, 7}, t = {&tri_vt, 6, 7};
  shape* objs[2] = {&r, &t};
  for (int i = 0; i < 2; i++) {
    emit("virt_area", i, (uint32_t)objs[i]->vt->area(objs[i]), 8);
    emit("virt_scale", i, (uint32_t)objs[i]->vt->scale(objs[i], 3), 8);
  }
  multi m = {&rect_vt, 2, 5, &multi_nvt, 9};
  void* second = &m.nvt;
  emit("virt_adjusted_this", 0, (uint32_t)(*(const named_vt**)second)->id(second), 8);
  emit("virt_multi_first_base", 0, (uint32_t)m.vt->area((shape*)&m), 8);
  IVal obj = {&ival_vt, 1, 1000};
  IVal* qi = 0;
  int32_t hr = obj.vt->QueryInterface(&obj, 0x1234, (void**)&qi);
  emit("com_qi_hr", 0, (uint32_t)hr, 8);
  emit("com_qi_refs", 0, obj.refs, 8);
  emit("com_get", 0, (uint32_t)qi->vt->Get(qi, 23), 8);
  qi->vt->Release(qi);
  emit("com_release_refs", 0, obj.refs, 8);
  void* none = (void*)1;
  hr = obj.vt->QueryInterface(&obj, 0x9999, &none);
  emit("com_qi_unsupported", 0, (uint32_t)hr | ((uint64_t)(none == 0) << 40), 16);
}

void run_core(void) {
  run_abs();
  run_mem();
  run_alias();
  run_fptr();
  run_virt();
}
