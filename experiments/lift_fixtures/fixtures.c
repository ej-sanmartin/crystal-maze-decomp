#include "fixtures.h"

#if !defined(FIX_ONLY) || FIX_ONLY == 1
// ---------------------------------------------------------------- f1
// Globals are reached through absolute addresses chosen by the linker
// (no relocations when linked /FIXED), like DAT_004724f8 in Maze.exe.
static int32_t g_table[16] = {3, 1, 4, 1, 5, 9, 2, 6,
                              5, 3, 5, 8, 9, 7, 9, 3};
static int32_t g_tail = 0x1234;
static int32_t* g_ptrs[4] = {&g_table[0], &g_table[5], &g_table[10], &g_tail};
static int32_t** g_root = g_ptrs;

FIX_API int32_t f1_table_sum(int32_t n) {
  int32_t s = 0;
  for (int32_t i = 0; i < n; i++) s += g_table[i & 15] * (i + 1);
  g_tail += s;  // mutates global state; callers see accumulated effects
  return s;
}

FIX_API int32_t f1_ptr_chain(int32_t i) { return *g_root[i & 3] + g_tail; }
#endif  // f1

#if !defined(FIX_ONLY) || FIX_ONLY == 2
// ---------------------------------------------------------------- f2
#if FIX_X86
#define X87_UNARY(op, x) __asm__ volatile(op : "+t"(x))
#endif

FIX_API double f2_dot3(double ax, double ay, double az, double bx, double by,
                       double bz) {
  return ax * bx + ay * by + az * bz;
}

FIX_API float f2_len3f(float x, float y, float z) {
  double s = (double)x * x + (double)y * y + (double)z * z;
#if FIX_X86
  X87_UNARY("fsqrt", s);
  return (float)s;
#else
  return (float)__builtin_sqrt(s);
#endif
}

FIX_API double f2_trig(double x) {
#if FIX_X86
  double s = x, c = x;
  X87_UNARY("fsin", s);
  X87_UNARY("fcos", c);
  return s * s + c * c * 0.5;
#else
  return __builtin_sin(x) * __builtin_sin(x) +
         __builtin_cos(x) * __builtin_cos(x) * 0.5;
#endif
}

FIX_API int32_t f2_round_trunc(double x) {
#if FIX_X86
  // frndint under the default control word (round to nearest even).
  double r = x;
  X87_UNARY("frndint", r);
  return (int32_t)r + (int32_t)x;  // second term truncates (cvttsd-like)
#else
  return (int32_t)__builtin_rint(x) + (int32_t)x;
#endif
}

FIX_API double f2_poly(double x) {
  // Horner form; with x87 the intermediates are 80-bit before rounding.
  return ((((0.1 * x + 0.2) * x + 0.3) * x + 0.4) * x + 0.5) * x + 0.6;
}
#endif  // f2

#if !defined(FIX_ONLY) || FIX_ONLY == 3
// ---------------------------------------------------------------- f3
FIX_API int32_t f3_cdecl(int32_t a, int32_t b, int32_t c, int32_t d) {
  return a - b * 2 + c * 3 - d * 5;
}
FIX_API int32_t FIX_STDCALL f3_stdcall(int32_t a, int32_t b, int32_t c) {
  return (a ^ b) + c * 7;
}
FIX_API int32_t FIX_FASTCALL f3_fastcall(int32_t a, int32_t b, int32_t c,
                                         int32_t d) {
  return a * 11 + b * 13 + c * 17 + d * 19;
}
FIX_API int64_t f3_ret64(int32_t a, int32_t b) {
  return (int64_t)a * (int64_t)b + 0x100000000ll;
}
FIX_API float f3_retfloat(float a, float b) { return a * b + 0.5f; }
#endif  // f3

#if !defined(FIX_ONLY) || FIX_ONLY == 4
// ---------------------------------------------------------------- f4
struct f4_vt;
struct f4_obj {
  const struct f4_vt* vt;
  int32_t base;
};
struct f4_vt {
  int32_t(FIX_THISCALL* get)(f4_obj*);
  int32_t(FIX_THISCALL* add)(f4_obj*, int32_t);
  int32_t(FIX_THISCALL* mul)(f4_obj*, int32_t);
  void(FIX_THISCALL* reset)(f4_obj*);
};
static int32_t FIX_THISCALL a_get(f4_obj* o) { return o->base; }
static int32_t FIX_THISCALL a_add(f4_obj* o, int32_t v) {
  o->base += v;
  return o->base;
}
static int32_t FIX_THISCALL a_mul(f4_obj* o, int32_t v) { return o->base * v; }
static void FIX_THISCALL a_reset(f4_obj* o) { o->base = 7; }
static int32_t FIX_THISCALL b_add(f4_obj* o, int32_t v) {
  o->base -= v;
  return o->base ^ 0x55;
}
static int32_t FIX_THISCALL b_mul(f4_obj* o, int32_t v) {
  return o->base + v * v;
}
static const struct f4_vt kVtA = {a_get, a_add, a_mul, a_reset};
static const struct f4_vt kVtB = {a_get, b_add, b_mul, a_reset};
static const struct f4_vt* const kVts[2] = {&kVtA, &kVtB};

FIX_API int32_t f4_run(int32_t kind, int32_t x) {
  f4_obj o = {kVts[kind & 1], 3};
  o.vt->reset(&o);
  int32_t r = o.vt->add(&o, x);
  r += o.vt->mul(&o, x + 1);
  r ^= o.vt->get(&o);
  return r;
}
#endif  // f4

#if !defined(FIX_ONLY) || FIX_ONLY == 5
// ---------------------------------------------------------------- f5
// VC6 frames link an EXCEPTION_REGISTRATION into fs:[0]. Here the "throw"
// walks that chain by hand (no OS involvement), so every lifter must model
// the segment-relative TEB word and the handler call.
#if FIX_X86
struct reg {
  struct reg* prev;
  int32_t (*handler)(struct reg*, int32_t);
};
static int32_t handler_fn(struct reg* r, int32_t code) {
  (void)r;
  return code * 3 + 1;
}
static inline struct reg* fs_head(void) {
  struct reg* p;
  __asm__ volatile("movl %%fs:0, %0" : "=r"(p));
  return p;
}
static inline void fs_set(struct reg* p) {
  __asm__ volatile("movl %0, %%fs:0" ::"r"(p) : "memory");
}
FIX_API int32_t f5_guarded(int32_t x) {
  struct reg frame;
  frame.prev = fs_head();
  frame.handler = handler_fn;
  fs_set(&frame);
  int32_t result;
  if (x > 10) {  // "throw": dispatch to the head of the chain
    struct reg* h = fs_head();
    result = h->handler(h, x);
  } else {
    result = x * 2;
  }
  fs_set(frame.prev);
  return result;
}
#else
FIX_API int32_t f5_guarded(int32_t x) { return x > 10 ? x * 3 + 1 : x * 2; }
#endif
#endif  // f5

#if !defined(FIX_ONLY) || FIX_ONLY == 6
// ---------------------------------------------------------------- f6
#if FIX_X86
// Real MMX opcodes via inline asm (clang >= 19 gates <mmintrin.h> on SSE2,
// which would not give a Pentium-MMX-era binary).
FIX_API int32_t f6_madd(const int16_t* a, const int16_t* b, int32_t n) {
  int32_t r;
  __asm__ volatile("pxor %%mm0, %%mm0" ::: "mm0");
  for (int32_t i = 0; i + 4 <= n; i += 4)
    __asm__ volatile(
        "movq (%0), %%mm1\n\t"
        "pmaddwd (%1), %%mm1\n\t"
        "paddd %%mm1, %%mm0"
        :
        : "r"(a + i), "r"(b + i)
        : "mm0", "mm1", "memory");
  __asm__ volatile(
      "movq %%mm0, %%mm1\n\t"
      "psrlq $32, %%mm1\n\t"
      "paddd %%mm1, %%mm0\n\t"
      "movd %%mm0, %0\n\t"
      "emms"
      : "=r"(r)
      :
      : "mm0", "mm1");
  return r;
}
FIX_API void f6_adds(const int16_t* a, const int16_t* b, int16_t* out,
                     int32_t n) {
  for (int32_t i = 0; i + 4 <= n; i += 4)
    __asm__ volatile(
        "movq (%0), %%mm0\n\t"
        "paddsw (%1), %%mm0\n\t"
        "movq %%mm0, (%2)"
        :
        : "r"(a + i), "r"(b + i), "r"(out + i)
        : "mm0", "memory");
  __asm__ volatile("emms");
}
FIX_API int32_t f6_pack(int32_t a, int32_t b, int32_t c, int32_t d) {
  int32_t r;
  __asm__ volatile(
      "movd %1, %%mm0\n\t"
      "movd %2, %%mm1\n\t"
      "punpckldq %%mm1, %%mm0\n\t"  // mm0 = {a, b}
      "movd %3, %%mm2\n\t"
      "movd %4, %%mm1\n\t"
      "punpckldq %%mm1, %%mm2\n\t"  // mm2 = {c, d}
      "packssdw %%mm2, %%mm0\n\t"   // words a, b, c, d, saturated
      "movq %%mm0, %%mm1\n\t"
      "psrlq $32, %%mm1\n\t"
      "pxor %%mm1, %%mm0\n\t"
      "movd %%mm0, %0\n\t"
      "emms"
      : "=r"(r)
      : "r"(a), "r"(b), "r"(c), "r"(d)
      : "mm0", "mm1", "mm2");
  return r;
}
#else
static int16_t sat16(int64_t v) {
  return v > 32767 ? 32767 : v < -32768 ? -32768 : (int16_t)v;
}
FIX_API int32_t f6_madd(const int16_t* a, const int16_t* b, int32_t n) {
  int32_t lo = 0, hi = 0;
  for (int32_t i = 0; i + 4 <= n; i += 4) {
    lo += a[i] * b[i] + a[i + 1] * b[i + 1];
    hi += a[i + 2] * b[i + 2] + a[i + 3] * b[i + 3];
  }
  return (int32_t)((uint32_t)lo + (uint32_t)hi);
}
FIX_API void f6_adds(const int16_t* a, const int16_t* b, int16_t* out,
                     int32_t n) {
  for (int32_t i = 0; i < (n & ~3); i++) out[i] = sat16((int32_t)a[i] + b[i]);
}
FIX_API int32_t f6_pack(int32_t a, int32_t b, int32_t c, int32_t d) {
  uint16_t w0 = (uint16_t)sat16(a), w1 = (uint16_t)sat16(b);
  uint16_t w2 = (uint16_t)sat16(c), w3 = (uint16_t)sat16(d);
  uint32_t lo = w0 | ((uint32_t)w1 << 16), hi = w2 | ((uint32_t)w3 << 16);
  return (int32_t)(lo ^ hi);
}
#endif
#endif  // f6

