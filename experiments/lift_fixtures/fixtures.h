// Independently authored x86 (IA-32) lifting fixtures. Each kernel stresses
// one challenge from docs/NATIVE_FEASIBILITY.md. No game code or data.
//
// Two builds of every kernel exist:
//   * x86 PE (zig, -mcpu=pentium2): the "original" that lifters consume and
//     that Wine executes as ground truth (see build.py, run_reference.py).
//   * host build (-DFIX_HOST): portable scalar C with the same semantics, used
//     as an independent reference on macOS arm64 and Windows x86-64.
#ifndef FIXTURES_H_
#define FIXTURES_H_

#include <stdint.h>

#ifdef FIX_HOST
#define FIX_X86 0
#define FIX_API
#define FIX_STDCALL
#define FIX_FASTCALL
#define FIX_THISCALL
#else
#define FIX_X86 1
#define FIX_API __attribute__((dllexport, noinline, used))
#define FIX_STDCALL __attribute__((stdcall))
#define FIX_FASTCALL __attribute__((fastcall))
#define FIX_THISCALL __attribute__((thiscall))
#endif

// f1: absolute addresses / data tables / global pointers.
FIX_API int32_t f1_table_sum(int32_t n);
FIX_API int32_t f1_ptr_chain(int32_t i);
// f2: x87.
FIX_API double f2_dot3(double ax, double ay, double az, double bx, double by,
                       double bz);
FIX_API float f2_len3f(float x, float y, float z);
FIX_API double f2_trig(double x);
FIX_API int32_t f2_round_trunc(double x);
FIX_API double f2_poly(double x);
// f3: MSVC calling conventions.
FIX_API int32_t f3_cdecl(int32_t a, int32_t b, int32_t c, int32_t d);
FIX_API int32_t FIX_STDCALL f3_stdcall(int32_t a, int32_t b, int32_t c);
FIX_API int32_t FIX_FASTCALL f3_fastcall(int32_t a, int32_t b, int32_t c,
                                         int32_t d);
FIX_API int64_t f3_ret64(int32_t a, int32_t b);
FIX_API float f3_retfloat(float a, float b);
// f4: indirect calls and virtual dispatch.
typedef struct f4_obj f4_obj;
FIX_API int32_t f4_run(int32_t kind, int32_t x);
// f5: MSVC-style exception frames on fs:[0] (x86) / explicit state (host).
FIX_API int32_t f5_guarded(int32_t x);
// f6: MMX.
FIX_API int32_t f6_madd(const int16_t* a, const int16_t* b, int32_t n);
FIX_API void f6_adds(const int16_t* a, const int16_t* b, int16_t* out,
                     int32_t n);
FIX_API int32_t f6_pack(int32_t a, int32_t b, int32_t c, int32_t d);

#endif  // FIXTURES_H_
