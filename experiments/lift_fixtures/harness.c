// Shared test driver: calls every kernel over deterministic inputs and prints
// one line per call with the raw result bits. The same source is built as
//   * an x86 PE exe (ground truth, run under Wine), and
//   * a host program (macOS arm64 / Windows x86-64) using the portable build.
// Output lines are compared by compare.py (exact, or by ulp for floats).
#include <stdint.h>

#include "fixtures.h"

#if FIX_X86
// Hand-declared Win32 so the runner needs no libc headers (-nostdlib).
typedef unsigned long DWORD_;
__declspec(dllimport) void* __attribute__((stdcall)) GetStdHandle(DWORD_);
__declspec(dllimport) int __attribute__((stdcall))
WriteFile(void*, const void*, DWORD_, DWORD_*, void*);
__declspec(dllimport) void __attribute__((stdcall)) ExitProcess(unsigned);
typedef unsigned long size_t_;
static void put(const char* s, size_t_ n) {
  DWORD_ w;
  WriteFile(GetStdHandle((DWORD_)-11), s, (DWORD_)n, &w, 0);
}
#define PUT_T size_t_
#else
#include <stdio.h>
static void put(const char* s, size_t n) { fwrite(s, 1, n, stdout); }
#endif

static char line[160];
static unsigned len;
static void str(const char* s) {
  while (*s) line[len++] = *s++;
}
static void hex(uint64_t v, int digits) {
  static const char d[] = "0123456789abcdef";
  for (int i = digits - 1; i >= 0; i--) line[len++] = d[(v >> (4 * i)) & 15];
}
static void begin(const char* name, const char* kind) {
  len = 0;
  str(name);
  str(" ");
  str(kind);
  str(" ");
}
static void end(void) {
  line[len++] = '\n';
  put(line, len);
}
static void emit_i(const char* name, uint64_t in, uint64_t out, int digits) {
  begin(name, "i");
  hex(in, 16);
  str(" => ");
  hex(out, digits);
  end();
}
static uint64_t dbits(double d) {
  union { double d; uint64_t u; } c;
  c.d = d;
  return c.u;
}
static uint32_t fbits(float f) {
  union { float f; uint32_t u; } c;
  c.f = f;
  return c.u;
}
static void emit_f(const char* name, double in, uint64_t bits, int digits) {
  uint64_t ib = dbits(in);
  begin(name, "f");
  hex(ib, 16);
  str(" => ");
  hex(bits, digits);
  end();
}
static uint32_t lcg(uint32_t* s) { return *s = *s * 1664525u + 1013904223u; }
static double dval(uint32_t* s) {
  return ((int32_t)(lcg(s) >> 8) - 8388608) / 1048576.0;  // [-8,8)
}
int run_all(void) {
  uint32_t s = 12345;  // reseeded per module so FIX_ONLY runs match
#if !defined(FIX_ONLY) || FIX_ONLY == 1
  for (int n = 0; n <= 40; n += 5) emit_i("f1_table_sum", n, (uint32_t)f1_table_sum(n), 8);
  for (int i = 0; i < 8; i++) emit_i("f1_ptr_chain", i, (uint32_t)f1_ptr_chain(i), 8);
#endif
#if !defined(FIX_ONLY) || FIX_ONLY == 2
  s = 12345u + 2;
  for (int i = 0; i < 24; i++) {
    double a[6];
    for (int k = 0; k < 6; k++) a[k] = dval(&s);
    emit_f("f2_dot3", a[0], dbits(f2_dot3(a[0], a[1], a[2], a[3], a[4], a[5])), 16);
    emit_f("f2_len3f", a[1], fbits(f2_len3f((float)a[0], (float)a[1], (float)a[2])), 8);
    emit_f("f2_trig", a[2], dbits(f2_trig(a[2])), 16);
    emit_f("f2_poly", a[3], dbits(f2_poly(a[3])), 16);
    emit_i("f2_round_trunc", dbits(a[4]), (uint32_t)f2_round_trunc(a[4]), 8);
  }
  emit_i("f2_round_trunc", 0x4004000000000000ull, (uint32_t)f2_round_trunc(2.5), 8);
  emit_i("f2_round_trunc", 0x400c000000000000ull, (uint32_t)f2_round_trunc(3.5), 8);
  emit_i("f2_round_trunc", 0xc004000000000000ull, (uint32_t)f2_round_trunc(-2.5), 8);
#endif
#if !defined(FIX_ONLY) || FIX_ONLY == 3
  s = 12345u + 3;
  for (int i = 0; i < 16; i++) {
    int32_t a = (int32_t)lcg(&s) >> 12, b = (int32_t)lcg(&s) >> 12;
    int32_t c = (int32_t)lcg(&s) >> 12, d = (int32_t)lcg(&s) >> 12;
    emit_i("f3_cdecl", (uint32_t)a, (uint32_t)f3_cdecl(a, b, c, d), 8);
    emit_i("f3_stdcall", (uint32_t)a, (uint32_t)f3_stdcall(a, b, c), 8);
    emit_i("f3_fastcall", (uint32_t)a, (uint32_t)f3_fastcall(a, b, c, d), 8);
    emit_i("f3_ret64", (uint32_t)a, (uint64_t)f3_ret64(a, b), 16);
    float x = (float)dval(&s), y = (float)dval(&s);
    emit_f("f3_retfloat", x, fbits(f3_retfloat(x, y)), 8);
  }
#endif
#if !defined(FIX_ONLY) || FIX_ONLY == 4
  for (int k = 0; k < 2; k++) {
    for (int x = -3; x <= 9; x += 3) {
      emit_i("f4_run", (uint32_t)(k * 100 + x), (uint32_t)f4_run(k, x), 8);
    }
  }
#endif
#if !defined(FIX_ONLY) || FIX_ONLY == 5
  for (int x = -2; x <= 14; x += 2) emit_i("f5_guarded", (uint32_t)x, (uint32_t)f5_guarded(x), 8);
#endif
#if !defined(FIX_ONLY) || FIX_ONLY == 6
  s = 12345u + 6;
  {
    int16_t a[16], b[16], o[16];
    for (int round = 0; round < 4; round++) {
      for (int i = 0; i < 16; i++) {
        a[i] = (int16_t)(lcg(&s) >> 16);
        b[i] = (int16_t)(lcg(&s) >> 16);
      }
      emit_i("f6_madd", (uint32_t)round, (uint32_t)f6_madd(a, b, 16), 8);
      for (int i = 0; i < 16; i++) o[i] = 0;
      f6_adds(a, b, o, 16);
      uint64_t h = 1469598103934665603ull;
      for (int i = 0; i < 16; i++) h = (h ^ (uint16_t)o[i]) * 1099511628211ull;
      emit_i("f6_adds", (uint32_t)round, h, 16);
      emit_i("f6_pack", (uint32_t)round,
             (uint32_t)f6_pack(a[0] * 3, a[1] * 5, a[2], a[3] * 9), 8);
    }
  }
#endif
  return 0;
}

#if FIX_X86
void fix_start(void) { ExitProcess((unsigned)run_all()); }
#else
int main(void) { return run_all(); }
#endif
