// Fixture group: MMX arithmetic, every instruction of the MMX set in the
// register and memory forms, plus the x87 aliasing rules. Original code.
#include "rt.h"

// Register form (mm0 = mm0 op mm1) and memory form (mm0 = mm0 op m64).
#define MMX_OP(op)                                                              \
  static NOINLINE uint64_t rr_##op(uint64_t a, uint64_t b) {                    \
    uint64_t r;                                                                 \
    __asm__ volatile("movq %1,%%mm0; movq %2,%%mm1; " #op " %%mm1,%%mm0; movq %%mm0,%0; emms" \
                     : "=m"(r) : "m"(a), "m"(b) : "mm0", "mm1");                \
    return r;                                                                   \
  }                                                                             \
  static NOINLINE uint64_t rm_##op(uint64_t a, uint64_t b) {                    \
    uint64_t r;                                                                 \
    __asm__ volatile("movq %1,%%mm0; " #op " %2,%%mm0; movq %%mm0,%0; emms"     \
                     : "=m"(r) : "m"(a), "m"(b) : "mm0");                       \
    return r;                                                                   \
  }
// Immediate shift forms.
#define MMX_SHI(op, n)                                                          \
  static NOINLINE uint64_t ri_##op##n(uint64_t a, uint64_t b) {                 \
    uint64_t r;                                                                 \
    (void)b;                                                                    \
    __asm__ volatile("movq %1,%%mm0; " #op " $" #n ",%%mm0; movq %%mm0,%0; emms" \
                     : "=m"(r) : "m"(a) : "mm0");                               \
    return r;                                                                   \
  }

MMX_OP(paddb) MMX_OP(paddw) MMX_OP(paddd) MMX_OP(paddsb) MMX_OP(paddsw)
MMX_OP(paddusb) MMX_OP(paddusw) MMX_OP(psubb) MMX_OP(psubw) MMX_OP(psubd)
MMX_OP(psubsb) MMX_OP(psubsw) MMX_OP(psubusb) MMX_OP(psubusw) MMX_OP(pmullw)
MMX_OP(pmulhw) MMX_OP(pmaddwd) MMX_OP(pcmpeqb) MMX_OP(pcmpeqw) MMX_OP(pcmpeqd)
MMX_OP(pcmpgtb) MMX_OP(pcmpgtw) MMX_OP(pcmpgtd) MMX_OP(packsswb)
MMX_OP(packssdw) MMX_OP(packuswb) MMX_OP(punpcklbw) MMX_OP(punpcklwd)
MMX_OP(punpckldq) MMX_OP(punpckhbw) MMX_OP(punpckhwd) MMX_OP(punpckhdq)
MMX_OP(pand) MMX_OP(pandn) MMX_OP(por) MMX_OP(pxor)
MMX_OP(psllw) MMX_OP(pslld) MMX_OP(psllq) MMX_OP(psrlw) MMX_OP(psrld)
MMX_OP(psrlq) MMX_OP(psraw) MMX_OP(psrad)
MMX_SHI(psllw, 1) MMX_SHI(psllw, 15) MMX_SHI(pslld, 7) MMX_SHI(pslld, 31)
MMX_SHI(psllq, 1) MMX_SHI(psllq, 63) MMX_SHI(psrlw, 3) MMX_SHI(psrlw, 16)
MMX_SHI(psrld, 5) MMX_SHI(psrld, 32) MMX_SHI(psrlq, 8) MMX_SHI(psrlq, 33)
MMX_SHI(psraw, 4) MMX_SHI(psraw, 255) MMX_SHI(psrad, 9) MMX_SHI(psrad, 40)

typedef uint64_t (*mmx_fn)(uint64_t, uint64_t);
typedef struct { const char* name; mmx_fn fn; int shift; } mmx_case;
#define RR(op) {"mmx_rr_" #op, rr_##op, 0}, {"mmx_rm_" #op, rm_##op, 0}
#define RS(op) {"mmx_rr_" #op, rr_##op, 1}, {"mmx_rm_" #op, rm_##op, 1}
#define RI(op, n) {"mmx_ri_" #op #n, ri_##op##n, 2}
static const mmx_case kCases[] = {
    RR(paddb), RR(paddw), RR(paddd), RR(paddsb), RR(paddsw), RR(paddusb), RR(paddusw),
    RR(psubb), RR(psubw), RR(psubd), RR(psubsb), RR(psubsw), RR(psubusb), RR(psubusw),
    RR(pmullw), RR(pmulhw), RR(pmaddwd), RR(pcmpeqb), RR(pcmpeqw), RR(pcmpeqd),
    RR(pcmpgtb), RR(pcmpgtw), RR(pcmpgtd), RR(packsswb), RR(packssdw), RR(packuswb),
    RR(punpcklbw), RR(punpcklwd), RR(punpckldq), RR(punpckhbw), RR(punpckhwd),
    RR(punpckhdq), RR(pand), RR(pandn), RR(por), RR(pxor),
    RS(psllw), RS(pslld), RS(psllq), RS(psrlw), RS(psrld), RS(psrlq), RS(psraw), RS(psrad),
    RI(psllw, 1), RI(psllw, 15), RI(pslld, 7), RI(pslld, 31), RI(psllq, 1), RI(psllq, 63),
    RI(psrlw, 3), RI(psrlw, 16), RI(psrld, 5), RI(psrld, 32), RI(psrlq, 8), RI(psrlq, 33),
    RI(psraw, 4), RI(psraw, 255), RI(psrad, 9), RI(psrad, 40),
};
static const uint64_t kEdge[] = {
    0x0ull, ~0ull, 0x8000800080008000ull, 0x7FFF7FFF7FFF7FFFull, 0x0123456789ABCDEFull,
    0xFEDCBA9876543210ull, 0x00FF00FF00FF00FFull, 0x8080808080808080ull,
    0xFFFF0000FFFF0000ull, 0x7F807F807F807F80ull, 0x0001FFFF8000FFFFull,
};
static const uint64_t kCounts[] = {0, 1, 3, 7, 8, 15, 16, 17, 31, 32, 33, 63, 64, 65, 0x100000000ull};

static NOINLINE uint32_t tag_word_after_mmx(int do_emms) {
  uint8_t env[28];
  uint64_t v = 0x1122334455667788ull;
  __asm__ volatile("fninit; movq %0,%%mm0" : : "m"(v) : "mm0");
  if (do_emms) __asm__ volatile("emms");
  __asm__ volatile("fnstenv %0; fldenv %0" : "=m"(env));
  __asm__ volatile("emms");
  return env[8] | (env[9] << 8) | ((uint32_t)env[4] << 16);  // tag word, status low byte
}
// All eight MMX registers written: each holds exponent 0xFFFF, so FNSTENV
// rebuilds every tag as "special" (10b): 0xAAAA, whatever was there before.
static NOINLINE uint32_t tag_all_written(void) {
  uint8_t env[28];
  uint64_t v = 0x1122334455667788ull;
  __asm__ volatile(
      "fninit; movq %1,%%mm0; movq %1,%%mm1; movq %1,%%mm2; movq %1,%%mm3\n\t"
      "movq %1,%%mm4; movq %1,%%mm5; movq %1,%%mm6; movq %1,%%mm7\n\t"
      "fnstenv %0; fldenv %0; emms"
      : "=m"(env) : "m"(v) : "mm0", "mm1", "mm2", "mm3", "mm4", "mm5", "mm6", "mm7");
  return env[8] | (env[9] << 8);
}
// 8 x87 loads fill R0..R7 with 1.0; the MMX view of every register is
// then the significand 0x8000000000000000.
static NOINLINE uint64_t alias_x87_to_mmx(void) {
  uint64_t r[8];
  __asm__ volatile("fninit; fld1; fld1; fld1; fld1; fld1; fld1; fld1; fld1");
  __asm__ volatile(
      "movq %%mm0,(%0); movq %%mm1,8(%0); movq %%mm2,16(%0); movq %%mm3,24(%0)\n\t"
      "movq %%mm4,32(%0); movq %%mm5,40(%0); movq %%mm6,48(%0); movq %%mm7,56(%0); emms"
      : : "r"(r) : "memory");
  return fnv(r, sizeof r);
}
static NOINLINE uint64_t fpu_after_emms(void) {  // x87 must work after EMMS
  double d;
  uint64_t v = 5;
  __asm__ volatile("fninit; movq %1,%%mm0; emms; fld1; fld1; faddp; fstpl %0" : "=m"(d) : "m"(v) : "mm0");
  union { double d; uint64_t u; } c;
  c.d = d;
  return c.u;
}
static NOINLINE uint64_t movd_forms(uint32_t x) {
  uint32_t lo;
  uint64_t q;
  __asm__ volatile("movd %2,%%mm0; movd %%mm0,%0; movq %%mm0,%1; emms" : "=r"(lo), "=m"(q) : "r"(x) : "mm0");
  return ((uint64_t)lo << 32) ^ q;
}

void run_mmx(void) {
  uint32_t s = 4242;
  uint64_t vec[27];
  int nv = 0;
  for (unsigned i = 0; i < sizeof kEdge / sizeof kEdge[0]; i++) vec[nv++] = kEdge[i];
  while (nv < 27) {
    uint64_t hi = lcg(&s);
    vec[nv++] = (hi << 32) | lcg(&s);
  }
  for (unsigned c = 0; c < sizeof kCases / sizeof kCases[0]; c++)
    for (int i = 0; i < nv; i++) {
      uint64_t b = kCases[c].shift == 1 ? kCounts[i % 15] : vec[(i * 5 + 3) % nv];
      emit(kCases[c].name, vec[i], kCases[c].fn(vec[i], b), 16);
    }
  emit("mmx_tag_no_emms", 0, tag_word_after_mmx(0), 12);
  emit("mmx_tag_after_emms", 0, tag_word_after_mmx(1), 12);
  emit("mmx_tag_all_written", 0, tag_all_written(), 8);
  emit("mmx_alias_x87", 0, alias_x87_to_mmx(), 16);
  emit("mmx_fpu_after_emms", 0, fpu_after_emms(), 16);
  for (int i = 0; i < 4; i++) emit("mmx_movd", vec[i], movd_forms((uint32_t)vec[i + 4]), 16);
}
