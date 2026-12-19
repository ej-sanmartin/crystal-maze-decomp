// Generic runtime support for lifted C: a software "TEB" for fs:[0] accesses.
//
// Lifters leave x86 segment accesses as intrinsics (__readfsdword /
// __writefsdword). This header supplies them over a static array, which is
// enough for MSVC-style frame registration that only saves and restores
// fs:[0]. It does NOT make exception dispatch work (nothing walks the chain).
#ifndef LIFT_SUPPORT_H_
#define LIFT_SUPPORT_H_

#include <stdint.h>

static uint32_t lift_fake_teb[16] = {0xFFFFFFFFu};

static inline int32_t __readfsdword(int32_t off) {
  return (int32_t)lift_fake_teb[(uint32_t)off / 4];
}

static inline void __writefsdword(int32_t off, int32_t value) {
  lift_fake_teb[(uint32_t)off / 4] = (uint32_t)value;
}

// RetDec leaves LLVM intrinsics as C-style names. round() is half away from
// zero, as llvm.round; (the x87 original used round-to-nearest-even).
#include <math.h>
static inline double llvm_round_f64(double x) { return round(x); }

#endif  // LIFT_SUPPORT_H_
