// Adapts lifted C (one fixture module) to the fixture API used by harness.c.
//
// Tool variants: default RetDec output; -DLIFT_GHIDRA for Ghidra output.
// Compile with -DLIFTED="path/fixN.c" -DLIFT_SHIM=N -DFIX_HOST -DFIX_ONLY=N.
// lift_check.py generates lift_rename.h / lift_unrename.h so that the lifted
// function F is visible here as L_F. Each shim passes the arguments exactly
// as the *lifted prototype* accepts them (no repair): when the lifter lost an
// argument or a return width, the measurement shows it.
#include <stdint.h>

#ifdef LIFT_SUPPORT
#include "lift_support.h"
#endif
#include "lift_rename.h"
#include LIFTED
#include "lift_unrename.h"
#include "fixtures.h"

#ifdef LIFT_GHIDRA
#define FASTCALL_ARGS a, b, c, d  // Ghidra recovers all four arguments
#else
#define FASTCALL_ARGS c, d  // RetDec's prototype has only the stack args
#endif

#if LIFT_SHIM == 1
int32_t f1_table_sum(int32_t n) { return L_f1_table_sum((uint32_t)n); }
int32_t f1_ptr_chain(int32_t i) { return L_f1_ptr_chain(i); }
#elif LIFT_SHIM == 2
double f2_dot3(double ax, double ay, double az, double bx, double by,
               double bz) {
  return (double)L_f2_dot3(ax, ay, az, bx, by, bz);
}
float f2_len3f(float x, float y, float z) {
  return (float)L_f2_len3f(x, y, z);  // lifted returns int32_t
}
double f2_trig(double x) { return (double)L_f2_trig(x); }
int32_t f2_round_trunc(double x) { return L_f2_round_trunc(x); }
double f2_poly(double x) { return (double)L_f2_poly(x); }
#elif LIFT_SHIM == 3
int32_t f3_cdecl(int32_t a, int32_t b, int32_t c, int32_t d) {
  return L_f3_cdecl(a, b, c, d);
}
int32_t f3_stdcall(int32_t a, int32_t b, int32_t c) {
  return L_f3_stdcall(a, b, c);
}
int32_t f3_fastcall(int32_t a, int32_t b, int32_t c, int32_t d) {
  return L_f3_fastcall(FASTCALL_ARGS);
}
int64_t f3_ret64(int32_t a, int32_t b) { return L_f3_ret64(a, b); }
float f3_retfloat(float a, float b) { return (float)L_f3_retfloat(a, b); }
#elif LIFT_SHIM == 4
int32_t f4_run(int32_t kind, int32_t x) { return L_f4_run(kind, x); }
#elif LIFT_SHIM == 5
int32_t f5_guarded(int32_t x) { return L_f5_guarded(x); }
#elif LIFT_SHIM == 6 && defined(LIFT_GHIDRA)
// Ghidra's prototypes return void for madd/pack (result kept in an MMX
// register it does not track), so those two can only report 0.
int32_t f6_madd(const int16_t* a, const int16_t* b, int32_t n) {
  L_f6_madd((undefined8*)a, (undefined8*)b, n);
  return 0;
}
void f6_adds(const int16_t* a, const int16_t* b, int16_t* out, int32_t n) {
  L_f6_adds((undefined8*)a, (undefined8*)b, (undefined8*)out, n);
}
int32_t f6_pack(int32_t a, int32_t b, int32_t c, int32_t d) {
  L_f6_pack(CONCAT44(b, a), CONCAT44(d, c));
  return 0;
}
#endif
