// Fixture group: DispCallFunc, the call ATL fires events through. Every
// result is a record compared against Wine's. Original code.
#include "rt.h"

typedef struct {
  uint16_t vt, pad[3];
  union {
    uint32_t u32;
    int16_t i16;
    uint64_t u64;
    double f64;
    float f32;
  } v;
} Var;

__declspec(dllimport) int WINAPI_ DispCallFunc(void*, uint32_t, int, uint16_t,
                                               uint32_t, const uint16_t*, Var**,
                                               Var*);

enum { VT_EMPTY_ = 0, VT_I2_ = 2, VT_I4_ = 3, VT_R4_ = 4, VT_R8_ = 5,
       VT_BOOL_ = 11, VT_VARIANT_ = 12, VT_I8_ = 20, VT_BYREF_I4 = 0x4003 };
enum { CC_FASTCALL_ = 0, CC_CDECL_ = 1, CC_STDCALL_ = 4 };

static uint32_t g_seen[8];

static int __stdcall mix(int a, double d, short s, int b) {
  g_seen[0] = (uint32_t)a;
  g_seen[1] = (uint32_t)(d * 1000);
  g_seen[2] = (uint32_t)(int)s;
  g_seen[3] = (uint32_t)b;
  return a + (int)d + s;
}
static int __cdecl sum3(int a, int b, int c) { return a * 100 + b * 10 + c; }

struct Obj;
static int __stdcall m_slot0(struct Obj* self) { (void)self; return 100; }
static int __stdcall m_take(struct Obj* self, int* out, Var v, int64_t big,
                            float f);
static void* const g_vtbl[] = {(void*)m_slot0, (void*)m_take};
static struct Obj { void* const* vtbl; int tag; } g_obj = {g_vtbl, 77};

static int __stdcall m_take(struct Obj* self, int* out, Var v, int64_t big,
                            float f) {
  *out = self->tag;
  g_seen[4] = v.vt;
  g_seen[5] = v.v.u32;
  g_seen[6] = (uint32_t)(big >> 32) ^ (uint32_t)big;
  g_seen[7] = (uint32_t)(int)(f * 10);
  return 5;
}

static float __stdcall ret_r4(int a) { return (float)a / 4; }
static double __stdcall ret_r8(int a) { return (double)a / 8; }
static int64_t __stdcall ret_i8(int a) { return (int64_t)a << 36; }

void run_dispcall(void) {
  Var a[4], r;
  Var* p[4] = {&a[0], &a[1], &a[2], &a[3]};
  for (int i = 0; i < 4; i++) a[i].v.u64 = 0;
  a[0].v.u32 = 40;
  a[1].v.f64 = 2.5;
  a[2].v.i16 = -3;
  a[3].v.i16 = -1;  // VARIANT_TRUE
  const uint16_t mix_types[] = {VT_I4_, VT_R8_, VT_I2_, VT_BOOL_};
  r.vt = 0xAAAA;
  emit("disp_hr", 0, (uint32_t)DispCallFunc(0, (uint32_t)(uintptr_t)mix,
                                            CC_STDCALL_, VT_I4_, 4, mix_types,
                                            p, &r), 8);
  emit("disp_vt", 0, r.vt, 4);
  emit("disp_result", 0, r.v.u32, 8);
  for (int i = 0; i < 4; i++) emit("disp_seen", i, g_seen[i], 8);

  const uint16_t three[] = {VT_I4_, VT_I4_, VT_I4_};
  a[1].v.u32 = 7;
  a[2].v.u32 = 9;
  emit("disp_hr", 1, (uint32_t)DispCallFunc(0, (uint32_t)(uintptr_t)sum3,
                                            CC_CDECL_, VT_I4_, 3, three, p,
                                            &r), 8);
  emit("disp_result", 1, r.v.u32, 8);

  int out = 0;
  a[0].v.u32 = (uint32_t)(uintptr_t)&out;
  a[1].v.u32 = 0;
  Var inner;
  inner.vt = VT_I4_;
  inner.v.u64 = 1234;
  p[1] = &inner;
  a[2].v.u64 = 0x1122334455667788ull;
  a[3].v.f32 = 6.5f;
  const uint16_t take[] = {VT_BYREF_I4, VT_VARIANT_, VT_I8_, VT_R4_};
  emit("disp_hr", 2, (uint32_t)DispCallFunc(&g_obj, 4, CC_STDCALL_, VT_I4_, 4,
                                            take, p, &r), 8);
  emit("disp_result", 2, r.v.u32, 8);
  emit("disp_out", 0, (uint32_t)out, 8);
  for (int i = 4; i < 8; i++) emit("disp_seen", i, g_seen[i], 8);
  p[1] = &a[1];

  r.vt = 0xAAAA;
  emit("disp_hr", 3, (uint32_t)DispCallFunc(&g_obj, 0, CC_STDCALL_, VT_EMPTY_,
                                            0, 0, 0, &r), 8);
  emit("disp_empty_vt", 0, r.vt, 4);

  a[0].v.u64 = 0;
  a[0].v.u32 = 9;
  const uint16_t one[] = {VT_I4_};
  emit("disp_hr", 4, (uint32_t)DispCallFunc(0, (uint32_t)(uintptr_t)ret_r4,
                                            CC_STDCALL_, VT_R4_, 1, one, p,
                                            &r), 8);
  emit("disp_r4", 0, r.v.u32, 8);
  emit("disp_hr", 5, (uint32_t)DispCallFunc(0, (uint32_t)(uintptr_t)ret_r8,
                                            CC_STDCALL_, VT_R8_, 1, one, p,
                                            &r), 8);
  emit("disp_r8", 0, r.v.u64, 16);
  emit("disp_hr", 6, (uint32_t)DispCallFunc(0, (uint32_t)(uintptr_t)ret_i8,
                                            CC_STDCALL_, VT_I8_, 1, one, p,
                                            &r), 8);
  emit("disp_i8", 0, r.v.u64, 16);
  emit("disp_bad_cc", 0, (uint32_t)DispCallFunc(0, (uint32_t)(uintptr_t)sum3,
                                                CC_FASTCALL_, VT_I4_, 0, 0, 0,
                                                &r), 8);
}
