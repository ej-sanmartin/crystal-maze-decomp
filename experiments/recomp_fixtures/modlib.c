// Fixture DLLs for cross-module tests. Built twice: -DMOD_A -> regdll_a.dll,
// -DMOD_B -> regdll_b.dll. Exports are cdecl (undecorated names); callbacks
// into the exe are stdcall. Original code.
#include "rt.h"

typedef int32_t (WINAPI_* cb_fn)(int32_t);
#define EXPORT __attribute__((dllexport, noinline, used))
#define EXPORT_DATA __attribute__((dllexport))

#ifdef MOD_A
EXPORT_DATA int32_t a_attach_count;
static int32_t g_data = 5;
EXPORT int32_t a_apply(cb_fn cb, int32_t x) { return cb(x * 2) + 1; }
EXPORT int32_t* a_data_ptr(void) { return &g_data; }
EXPORT int32_t a_read_data(void) { return g_data; }
EXPORT int32_t a_chain(int32_t x) {
  void* b = LoadLibraryA("regdll_b.dll");
  int32_t (*compute)(int32_t) = (int32_t(*)(int32_t))GetProcAddress(b, "b_compute");
  return compute(x) + 7;
}
// Faults raised in this DLL's code, for handlers in the exe's SEH chain.
EXPORT int32_t a_fault(int what, volatile int32_t* p, int32_t d) {
  return what == 0 ? 100 / d : *p;
}
// The DLL calls an object the exe implements (COM-style, two interfaces).
typedef struct iface { const struct ivt* vt; } iface;
struct ivt { int32_t (WINAPI_* add)(iface*, int32_t); int32_t (WINAPI_* get)(iface*); };
EXPORT int32_t a_use_iface(iface* p, int32_t n) {
  int32_t s = 0;
  for (int32_t i = 1; i <= n; i++) s += p->vt->add(p, i);
  return s * 100 + p->vt->get(p);
}
int WINAPI_ mod_entry(void* h, uint32_t reason, void* r) {
  (void)h; (void)r;
  if (reason == 1) a_attach_count++;
  return 1;
}
#else
EXPORT_DATA int32_t b_attach_count;
static int32_t g_calls;
typedef struct { int32_t (WINAPI_* run)(void*, cb_fn, int32_t); int32_t magic; } vt_t;
typedef struct { const vt_t* vt; int32_t state; } obj_t;
static int32_t WINAPI_ obj_run(void* self, cb_fn cb, int32_t x) {
  obj_t* o = (obj_t*)self;
  o->state += x;
  return cb(o->state) * 2;
}
static const vt_t g_vt = {obj_run, 0x0B0B};
static obj_t g_obj = {&g_vt, 10};
EXPORT obj_t* b_make_obj(void) { return &g_obj; }
EXPORT int32_t b_compute(int32_t x) {
  g_calls++;
  double d = (double)x * 1.5;  // x87 inside the DLL
  return (int32_t)(d * d) + g_calls;
}
int WINAPI_ mod_entry(void* h, uint32_t reason, void* r) {
  (void)h; (void)r;
  if (reason == 1) b_attach_count++;
  return 1;
}
#endif
