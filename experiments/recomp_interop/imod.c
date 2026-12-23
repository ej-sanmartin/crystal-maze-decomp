// Fixture DLLs for the loader/interop tests. One source, built once per
// -DMOD_x: idep_b (the dependency), idep_a (imports from idep_b: functions
// and a data symbol), ifail (DllMain refuses to attach). Original code.
#include "../recomp_fixtures/rt.h"

__declspec(dllimport) void WINAPI_ Sleep(DWORD_);


#define EXPORT __attribute__((dllexport, noinline, used))
#define EXPORT_DATA __attribute__((dllexport))
#define IMPORT __declspec(dllimport)

#ifdef MOD_B
// Order in which the modules' DllMains ran, and a flag set by idep_b's.
EXPORT_DATA int32_t b_ready;
EXPORT_DATA int32_t b_tags[8];
EXPORT_DATA int32_t b_ntags;
EXPORT void b_log(int32_t tag) {
  if (b_ntags < 8) b_tags[b_ntags++] = tag;
}
EXPORT int32_t b_val(int32_t x) { return x * 3 + 1; }
int WINAPI_ mod_entry(void* h, uint32_t reason, void* r) {
  (void)h; (void)r;
  if (reason == 1) {
    b_ready = 0x42;
    b_log(0xB1);
  } else if (reason == 0) {
    b_log(0xB0);
  }
  return 1;
}
#else
IMPORT int32_t b_ready;
IMPORT void b_log(int32_t);
IMPORT int32_t b_val(int32_t);
#ifdef MOD_A
static int32_t g_saw;
EXPORT int32_t a_calls_b(int32_t x) { return b_val(x) + 100; }
EXPORT int32_t a_saw_ready(void) { return g_saw; }
int WINAPI_ mod_entry(void* h, uint32_t reason, void* r) {
  (void)h; (void)r;
  if (reason == 1) {
    g_saw = b_ready;  // 0x42 only if idep_b's DllMain already ran
    b_log(0xA1);
    // Hang-diagnostics case: a DllMain that never returns.
    if (has_arg(" fail_hang_init"))
      for (;;) Sleep(50);
  }
  return 1;
}
#elif defined(MOD_GHOST)
// Imports a function idep_b does not export (failcases.py fail_ghost): the
// load must succeed, and only the call may fail.
IMPORT void b_ghost(void);
EXPORT void g_call(void) { b_ghost(); }
int WINAPI_ mod_entry(void* h, uint32_t reason, void* r) {
  (void)h; (void)reason; (void)r;
  return 1;
}
#else  // MOD_FAIL
int WINAPI_ mod_entry(void* h, uint32_t reason, void* r) {
  (void)h; (void)r;
  b_log(reason == 1 ? 0xF1 : reason == 0 ? 0xF0 : 0xF2);
  return reason == 1 ? 0 : 1;  // refuse to attach
}
#endif
#endif
