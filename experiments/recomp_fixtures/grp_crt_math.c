// Fixture group "crt" (part 3): msvcrt math on the 32-bit ABI (doubles on
// the stack, result in ST(0)), _ftol and the _CI* register forms, resolved
// with GetProcAddress and compared against Wine's msvcrt. Original code.
#include "rt.h"

typedef double (*f1_t)(double);
typedef double (*f2_t)(double, double);

static uint64_t bits(double d) {
  union { double d; uint64_t u; } c;
  c.d = d;
  return c.u;
}

static double dbl(uint64_t u) {
  union { double d; uint64_t u; } c;
  c.u = u;
  return c.d;
}

static const double kX[] = {0.0, 0.5, 1.0, 2.0, 3.14159, -0.75, 10.0, 123.456,
                            -2.5, 1e-5};
#define NX (int)(sizeof(kX) / sizeof(kX[0]))

// One-argument functions over kX (domain errors give NaN/inf: the record
// is the raw bit pattern, so NaN sign must match as well).
static void unary(void* m, const char* name) {
  f1_t f = (f1_t)GetProcAddress(m, name);
  char buf[48];
  for (int i = 0; i < NX; i++) {
    int n = 0;
    for (const char* s = name; *s; s++) buf[n++] = *s;
    buf[n++] = '_';
    buf[n++] = (char)('a' + i);
    buf[n] = 0;
    emit(buf, bits(kX[i]), bits(f(kX[i])), 16);
  }
}

static void binary(void* m, const char* name) {
  f2_t f = (f2_t)GetProcAddress(m, name);
  static const double kY[] = {1.0, 2.0, -3.0, 0.5, 7.25};
  char buf[48];
  for (int i = 0; i < 5; i++) {
    int n = 0;
    for (const char* s = name; *s; s++) buf[n++] = *s;
    buf[n++] = '_';
    buf[n++] = (char)('a' + i);
    buf[n] = 0;
    emit(buf, bits(kX[i + 1]) ^ bits(kY[i]), bits(f(kX[i + 1], kY[i])), 16);
  }
}

// fld a; call fn; fstp res
static double ci1(void* fn, double a) {
  double r;
  __asm__ volatile("fldl %1; call *%2; fstpl %0"
                   : "=m"(r) : "m"(a), "r"(fn)
                   : "eax", "ecx", "edx", "memory", "cc", "st", "st(1)", "st(2)");
  return r;
}

// fld a; fld b; call fn; fstp res  (ST(1) = a, ST(0) = b)
static double ci2(void* fn, double a, double b) {
  double r;
  __asm__ volatile("fldl %1; fldl %2; call *%3; fstpl %0"
                   : "=m"(r) : "m"(a), "m"(b), "r"(fn)
                   : "eax", "ecx", "edx", "memory", "cc", "st", "st(1)", "st(2)");
  return r;
}

// fld a; call _ftol -> EDX:EAX
static int64_t ftol(void* fn, double a) {
  uint32_t lo, hi;
  __asm__ volatile("fldl %2; call *%3"
                   : "=a"(lo), "=d"(hi) : "m"(a), "r"(fn)
                   : "ecx", "memory", "cc", "st", "st(1)");
  return (int64_t)(((uint64_t)hi << 32) | lo);
}

static void crt_ci(void* m) {
  void* pow_ = GetProcAddress(m, "_CIpow");
  void* fmod_ = GetProcAddress(m, "_CIfmod");
  void* acos_ = GetProcAddress(m, "_CIacos");
  void* asin_ = GetProcAddress(m, "_CIasin");
  emit("crt_ci_pow", 0, bits(ci2(pow_, 2.0, 10.0)), 16);
  emit("crt_ci_pow_frac", 0, bits(ci2(pow_, 9.0, 0.5)), 16);
  emit("crt_ci_fmod", 0, bits(ci2(fmod_, 10.5, 3.0)), 16);
  emit("crt_ci_fmod_neg", 0, bits(ci2(fmod_, -10.5, 3.0)), 16);
  emit("crt_ci_acos", 0, bits(ci1(acos_, 0.5)), 16);
  emit("crt_ci_asin", 0, bits(ci1(asin_, 0.5)), 16);
  emit("crt_ci_acos_dom", 0, bits(ci1(acos_, 2.0)), 16);
}

static void crt_ftol(void* m) {
  void* fn = GetProcAddress(m, "_ftol");
  static const double v[] = {0.0, 1.9, -1.9, 2147483648.5, -4294967296.25,
                             123456789012.75, 9.3e18, -9.3e18, 1e19};
  char name[] = "crt_ftol_a";
  for (int i = 0; i < 9; i++, name[9]++)
    emit(name, bits(v[i]), (uint64_t)ftol(fn, v[i]), 16);
  // The rounding control is restored: the next fistp rounds to nearest.
  int32_t r;
  double two_half = 2.5;
  __asm__ volatile("fldl %1; fistpl %0" : "=m"(r) : "m"(two_half) : "st", "memory");
  emit("crt_ftol_rc_restored", 0, (uint32_t)r, 8);
}

static void crt_misc(void* m) {
  int (*isnan_)(double) = (int (*)(double))GetProcAddress(m, "_isnan");
  emit("crt_isnan_nan", 0, isnan_(dbl(0x7FF8000000000000ull)) != 0, 2);
  emit("crt_isnan_one", 0, isnan_(1.0) != 0, 2);
  emit("crt_isnan_inf", 0, isnan_(dbl(0x7FF0000000000000ull)) != 0, 2);
  double (*frexp_)(double, int*) = (double (*)(double, int*))GetProcAddress(m, "frexp");
  int e = 99;
  emit("crt_frexp_m", 0, bits(frexp_(48.0, &e)), 16);
  emit("crt_frexp_e", 0, (uint32_t)e, 8);
  emit("crt_frexp_neg_m", 0, bits(frexp_(-0.1, &e)), 16);
  emit("crt_frexp_neg_e", 0, (uint32_t)e, 8);
  emit("crt_frexp_zero_m", 0, bits(frexp_(0.0, &e)), 16);
  emit("crt_frexp_zero_e", 0, (uint32_t)e, 8);
  double (*ldexp_)(double, int) = (double (*)(double, int))GetProcAddress(m, "ldexp");
  emit("crt_ldexp", 0, bits(ldexp_(0.75, 5)), 16);
  emit("crt_ldexp_neg", 0, bits(ldexp_(3.0, -4)), 16);
  emit("crt_ldexp_big", 0, bits(ldexp_(1.0, 2000)), 16);
  double (*atof_)(const char*) = (double (*)(const char*))GetProcAddress(m, "atof");
  static const char* const s[] = {"3.25", "  -17.5e2xyz", "+.5", "1e", "1e+", "abc",
                                  "0x10", "inf", "nan", "", "12345678901234567890",
                                  "1e400", "-0", "7.", ".e3"};
  char name[] = "crt_atof_a";
  for (int i = 0; i < 15; i++, name[9]++)
    emit(name, 0, bits(atof_(s[i])), 16);
}

void run_crt_math(void) {
  void* m = LoadLibraryA("msvcrt.dll");
  static const char* const un[] = {"sin", "cos", "tan", "asin", "acos", "atan",
                                   "exp", "log", "log10", "sqrt", "fabs", "floor",
                                   "ceil"};
  for (int i = 0; i < 13; i++) unary(m, un[i]);
  static const char* const bn[] = {"atan2", "pow", "fmod", "_hypot"};
  for (int i = 0; i < 4; i++) binary(m, bn[i]);
  crt_ci(m);
  crt_ftol(m);
  crt_misc(m);
}
