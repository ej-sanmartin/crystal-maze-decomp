// Fixture group: x87 precision control, rounding control, status flags
// and transcendental instructions, with raw 80-bit results. Original code.
#include "rt.h"

#define CW(pc, rc) ((uint16_t)(0x003F | ((pc) << 8) | ((rc) << 10)))
static const uint16_t kPc[3] = {0, 2, 3};  // 24, 53, 64-bit significand

static const uint64_t kVals[8] = {
    0x3FD5555555555555ull,  // 1/3
    0x3FE5555555555555ull,  // 2/3
    0x3FB999999999999Aull,  // 0.1
    0x7E37E43C8800759Cull,  // 1e300
    0x01A56E1FC2F8F359ull,  // 1e-300
    0x400921FB54442D18ull,  // pi
    0xC004000000000000ull,  // -2.5
    0x3FF0000000000001ull,  // 1 + 2^-52
};
static double dv(int i) {
  union { uint64_t u; double d; } c;
  c.u = kVals[i & 7];
  return c.d;
}

#define BIN_OP(NAME, INSN)                                                      \
  static NOINLINE void NAME(double a, double b, uint16_t cw, R80* r) {          \
    uint16_t sw, save;                                                          \
    __asm__ volatile("fnstcw %0" : "=m"(save));                                 \
    __asm__ volatile("fldcw %0" : : "m"(cw));                                   \
    __asm__ volatile("fldl %1; " INSN " %2; fstpt %0" : "=m"(r->b) : "m"(a), "m"(b)); \
    __asm__ volatile("fnstsw %0; fnclex" : "=m"(sw));                           \
    __asm__ volatile("fldcw %0" : : "m"(save));                                 \
    r->sw = sw & 0x7FFF;                                                        \
  }
BIN_OP(x_fadd, "faddl")
BIN_OP(x_fsub, "fsubl")
BIN_OP(x_fmul, "fmull")
BIN_OP(x_fdiv, "fdivl")

#define UN_OP(NAME, INSN)                                                       \
  static NOINLINE void NAME(double a, uint16_t cw, R80* r) {                    \
    uint16_t sw, save;                                                          \
    __asm__ volatile("fnstcw %0" : "=m"(save));                                 \
    __asm__ volatile("fldcw %0" : : "m"(cw));                                   \
    __asm__ volatile("fldl %1; " INSN "; fstpt %0" : "=m"(r->b) : "m"(a));      \
    __asm__ volatile("fnstsw %0; fnclex" : "=m"(sw));                           \
    __asm__ volatile("fldcw %0" : : "m"(save));                                 \
    r->sw = sw & 0x7FFF;                                                        \
  }
UN_OP(x_fsqrt, "fsqrt")
UN_OP(x_frndint, "frndint")
UN_OP(x_fsin, "fsin")
UN_OP(x_fcos, "fcos")
UN_OP(x_f2xm1, "f2xm1")

// st = f(b-operand loaded first, a loaded second): fscale/fprem/fyl2x/fpatan.
#define TWO_OP(NAME, INSN, CLEANUP)                                             \
  static NOINLINE void NAME(double a, double b, uint16_t cw, R80* r) {          \
    uint16_t sw, save;                                                          \
    __asm__ volatile("fnstcw %0" : "=m"(save));                                 \
    __asm__ volatile("fldcw %0" : : "m"(cw));                                   \
    __asm__ volatile("fldl %2; fldl %1; " INSN "; fstpt %0" CLEANUP          \
                     : "=m"(r->b) : "m"(a), "m"(b));                            \
    __asm__ volatile("fnstsw %0; fnclex" : "=m"(sw));                           \
    __asm__ volatile("fldcw %0" : : "m"(save));                                 \
    r->sw = sw & 0x7FFF;                                                        \
  }
TWO_OP(x_fscale, "fscale", "; fstp %%st(0)")  // leaves st1 behind: pop it
TWO_OP(x_fprem, "fprem", "; fstp %%st(0)")
TWO_OP(x_fprem1, "fprem1", "; fstp %%st(0)")
TWO_OP(x_fyl2x, "fyl2x", "")  // pops its operands itself
TWO_OP(x_fpatan, "fpatan", "")

static NOINLINE int32_t x_fistp(double a, uint16_t cw) {
  int32_t out;
  uint16_t save;
  __asm__ volatile("fnstcw %0" : "=m"(save));
  __asm__ volatile("fldcw %0" : : "m"(cw));
  __asm__ volatile("fldl %1; fistpl %0" : "=m"(out) : "m"(a));
  __asm__ volatile("fnclex; fldcw %0" : : "m"(save));
  return out;
}
static NOINLINE uint32_t x_fcom(double a, double b) {  // C3/C2/C0 after fcom
  uint16_t sw;
  __asm__ volatile("fldl %1; fldl %2; fcompp; fnstsw %0; fnclex" : "=m"(sw) : "m"(b), "m"(a));
  return sw & 0x4500;
}
static NOINLINE uint32_t x_fxam(uint64_t bits) {
  uint16_t sw;
  __asm__ volatile("fldl %1; fxam; fnstsw %0; fstp %%st(0)" : "=m"(sw) : "m"(bits));
  return sw & 0x4700;
}
static NOINLINE uint64_t x_fild64(int64_t v) {  // exact int64 -> 80-bit -> double
  double d;
  __asm__ volatile("fildll %1; fstpl %0" : "=m"(d) : "m"(v));
  union { double d; uint64_t u; } c;
  c.d = d;
  return c.u;
}

// An integer division between two x87 instructions (the shape MSVC emits
// for mixed code): fild num; q = num / den; fistp; returns num + q.
static NOINLINE int32_t x_idiv_mixed(int32_t num, int32_t den) {
  int32_t out, q;
  __asm__ volatile("fildl %2; movl %2, %%eax; cdq; idivl %3; fistpl %0"
                   : "=m"(out), "=&a"(q) : "m"(num), "r"(den) : "edx", "cc");
  return out + q;
}

static void out80(const char* name, uint64_t in, const R80* r) {
  char buf[32];
  fmt80(buf, r->b, r->sw);
  emit_str(name, in, buf);
}

void run_x87(void) {
  static const char* const kPcName[3] = {"p24", "p53", "p64"};
  static const char* const kRcName[4] = {"rn", "rd", "ru", "rz"};
  char name[48];
  for (int pc = 0; pc < 3; pc++)
    for (int rc = 0; rc < 4; rc++) {
      const uint16_t cw = CW(kPc[pc], rc);
      for (int i = 0; i < 8; i++) {
        const double a = dv(i), b = dv(i * 3 + 1);
        R80 r;
        static void (*const bin[4])(double, double, uint16_t, R80*) = {x_fadd, x_fsub, x_fmul, x_fdiv};
        static const char* const bn[4] = {"fadd", "fsub", "fmul", "fdiv"};
        for (int k = 0; k < 4; k++) {
          bin[k](a, b, cw, &r);
          name[0] = 0;
          const char* parts[] = {"x87_", bn[k], "_", kPcName[pc], "_", kRcName[rc]};
          int n = 0;
          for (unsigned q = 0; q < 6; q++)
            for (const char* s = parts[q]; *s;) name[n++] = *s++;
          name[n] = 0;
          out80(name, kVals[i] ^ (kVals[(i * 3 + 1) & 7] << 1), &r);
        }
        x_fsqrt(dv(i) < 0 ? -dv(i) : dv(i), cw, &r);
        out80(pc == 0 ? "x87_fsqrt_p24" : pc == 1 ? "x87_fsqrt_p53" : "x87_fsqrt_p64", kVals[i] + rc, &r);
        x_frndint(a * 1000.0, cw, &r);
        out80(rc == 0 ? "x87_frndint_rn" : rc == 1 ? "x87_frndint_rd" : rc == 2 ? "x87_frndint_ru" : "x87_frndint_rz", kVals[i] + pc, &r);
      }
    }
  const uint16_t cw64 = CW(3, 0);
  for (int i = 0; i < 8; i++) {
    R80 r;
    x_fsin(dv(i), cw64, &r); out80("x87_fsin", kVals[i], &r);
    x_fcos(dv(i), cw64, &r); out80("x87_fcos", kVals[i], &r);
    double dom = dv(i) * 0.25;  // f2xm1 is undefined outside [-1, 1]
    if (!(dom > -1.0 && dom < 1.0)) dom = (i & 1) ? 0.75 : -0.5;
    x_f2xm1(dom, cw64, &r); out80("x87_f2xm1", kVals[i], &r);
    x_fscale(dv(i), 3.0, cw64, &r); out80("x87_fscale", kVals[i], &r);
    x_fprem(dv(i) * 1000.0, dv(i + 2) + 1.0, cw64, &r); out80("x87_fprem", kVals[i], &r);
    x_fprem1(dv(i) * 1000.0, dv(i + 2) + 1.0, cw64, &r); out80("x87_fprem1", kVals[i], &r);
    x_fyl2x(dv(i) < 0 ? 2.0 : dv(i), 1.5, cw64, &r); out80("x87_fyl2x", kVals[i], &r);
    x_fpatan(dv(i), dv(i + 3), cw64, &r); out80("x87_fpatan", kVals[i], &r);
  }
  for (int rc = 0; rc < 4; rc++)
    for (int i = 0; i < 8; i++) {
      double v = (double)(i - 3) + 0.5 * (i & 1) + 0.25;
      emit(rc == 0 ? "x87_fistp_rn" : rc == 1 ? "x87_fistp_rd" : rc == 2 ? "x87_fistp_ru" : "x87_fistp_rz",
           (uint32_t)i, (uint32_t)x_fistp(v, CW(3, rc)), 8);
    }
  emit("x87_fistp_overflow", 0, (uint32_t)x_fistp(3.0e10, cw64), 8);  // integer indefinite
  static const uint64_t kCmp[7] = {0x3FF0000000000000ull, 0xBFF0000000000000ull, 0x0ull, 0x8000000000000000ull,
                                   0x7FF0000000000000ull, 0x7FF8000000000000ull, 0xFFF0000000000000ull};
  for (int i = 0; i < 7; i++)
    for (int j = 0; j < 7; j++) {
      union { uint64_t u; double d; } a, b;
      a.u = kCmp[i]; b.u = kCmp[j];
      emit("x87_fcom_flags", ((uint64_t)i << 8) | (uint64_t)j, x_fcom(a.d, b.d), 4);
    }
  for (int i = 0; i < 7; i++) emit("x87_fxam", i, x_fxam(kCmp[i]), 4);
  emit("x87_fxam", 99, x_fxam(0x0000000000000001ull), 4);  // denormal
  emit("x87_fild64_exact", 0, x_fild64(0x7FFFFFFFFFFFFFFFll), 16);
  emit("x87_fild64_round", 0, x_fild64(0x0020000000000001ll), 16);
  for (int i = 0; i < 4; i++)
    emit("x87_idiv_mixed", (uint32_t)i,
         (uint32_t)x_idiv_mixed(1000 * i - 1500, 7 - 4 * i), 8);
}
