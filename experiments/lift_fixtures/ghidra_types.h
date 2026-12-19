// Generic type/intrinsic definitions that make Ghidra decompiler output
// compile as C on 64-bit hosts. Mappings are the documented meaning of each
// Ghidra name; nothing here is specific to a fixture.
#ifndef GHIDRA_TYPES_H_
#define GHIDRA_TYPES_H_

#include <math.h>
#include <stdint.h>

typedef unsigned char undefined, undefined1, byte, uchar;
typedef unsigned short undefined2, ushort;
typedef uint32_t undefined4, uint, ulong;
typedef uint64_t undefined8, ulonglong;
typedef long long longlong, long64;
typedef long double float10;
typedef void code;  // Ghidra's "code" is a function-pointer target type

#define __cdecl
#define __fastcall
#define __stdcall
#define __thiscall
#define CONCAT44(hi, lo) \
  (((uint64_t)(uint32_t)(hi) << 32) | (uint32_t)(lo))
#define SQRT(x) sqrtl(x)
// FLOAT_ROUND in Ghidra p-code; frndint under the default x87 control word
// rounds to nearest-even, which is rint().
#define ROUND(x) rint(x)
#define fsin(x) sinl(x)
#define fcos(x) cosl(x)

// fs:[0] as a software "TEB" slot (see lift_support.h for the RetDec case).
static void* ExceptionList;

// MMX p-code user ops, defined from the Intel manual on 64-bit lanes.
static inline int16_t mmx_sat16(int32_t v) {
  return v > 32767 ? 32767 : (v < -32768 ? -32768 : (int16_t)v);
}

// PMADDWD: multiply signed words, add adjacent pairs into two dwords.
static inline uint64_t pmaddwd(uint64_t a, uint64_t b) {
  uint64_t r = 0;
  for (int i = 0; i < 2; i++) {
    int16_t* x = (int16_t*)&a + 2 * i;
    int16_t* y = (int16_t*)&b + 2 * i;
    uint32_t d = (uint32_t)((int32_t)x[0] * y[0] + (int32_t)x[1] * y[1]);
    r |= (uint64_t)d << (32 * i);
  }
  return r;
}

// PADDSW: signed saturating add of four words.
static inline uint64_t paddsw(uint64_t a, uint64_t b) {
  uint64_t r = 0;
  for (int i = 0; i < 4; i++) {
    int32_t s = (int16_t)(a >> (16 * i)) + (int16_t)(b >> (16 * i));
    r |= (uint64_t)(uint16_t)mmx_sat16(s) << (16 * i);
  }
  return r;
}

// PACKSSDW: saturate four dwords (a low, b high) to four words.
static inline uint64_t packssdw(uint64_t a, uint64_t b) {
  uint64_t r = 0;
  for (int i = 0; i < 2; i++) {
    r |= (uint64_t)(uint16_t)mmx_sat16((int32_t)(a >> (32 * i)))
         << (16 * i);
    r |= (uint64_t)(uint16_t)mmx_sat16((int32_t)(b >> (32 * i)))
         << (16 * i + 32);
  }
  return r;
}

#endif  // GHIDRA_TYPES_H_
