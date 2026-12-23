// Fixture group: VariantChangeType between numbers, booleans and strings.
// Every result is a record compared against Wine's. Original code.
#include "rt.h"

typedef struct {
  uint16_t vt, pad[3];
  union {
    uint32_t u32;
    uint64_t u64;
    double f64;
    float f32;
    void* str;
  } v;
} Var;

__declspec(dllimport) int WINAPI_ VariantChangeType(Var*, Var*, uint16_t,
                                                    uint16_t);
__declspec(dllimport) void* WINAPI_ SysAllocString(const uint16_t*);

static const uint16_t kTargets[] = {2, 3, 4, 5, 11, 17};  // I2 I4 R4 R8
                                                          // BOOL UI1

// Records the conversion of *src to every target type.
static void convert(uint32_t id, Var* src) {
  for (uint32_t t = 0; t < sizeof kTargets / sizeof kTargets[0]; t++) {
    Var out;
    out.vt = 0;
    out.v.u64 = 0;
    const uint32_t hr =
        (uint32_t)VariantChangeType(&out, src, 0, kTargets[t]);
    emit("var_hr", id << 8 | t, hr, 8);
    if (hr) continue;
    emit("var_vt", id << 8 | t, out.vt, 4);
    uint64_t v = out.v.u64;
    if (out.vt == 2 || out.vt == 11) v &= 0xFFFF;
    if (out.vt == 17) v &= 0xFF;
    if (out.vt == 3 || out.vt == 4) v &= 0xFFFFFFFFu;
    emit("var_value", id << 8 | t, v, 16);
  }
}

void run_variant(void) {
  static const double reals[] = {0,    1,     -1,    2.5,     3.5,   -2.5,
                                 200.4, 40000, 3e9,  1e39};
  Var src;
  uint32_t id = 0;
  for (uint32_t i = 0; i < sizeof reals / sizeof reals[0]; i++) {
    src.vt = 5;
    src.v.f64 = reals[i];
    convert(id++, &src);
  }
  static const uint16_t* const strings[] = {
      u"12", u" -7 ", u"2.5", u"abc", u"", u"1e3", u"12a"};
  for (uint32_t i = 0; i < sizeof strings / sizeof strings[0]; i++) {
    src.vt = 8;
    src.v.u64 = 0;
    src.v.str = SysAllocString(strings[i]);
    convert(id++, &src);
  }
  static const uint16_t types[] = {0, 1, 11, 2, 19};  // EMPTY NULL BOOL I2 UI4
  for (uint32_t i = 0; i < sizeof types / sizeof types[0]; i++) {
    src.vt = types[i];
    src.v.u64 = 0;
    src.v.u32 = 0xFFFFFFFF;
    convert(id++, &src);
  }
  src.vt = 3;  // in place
  src.v.u64 = 0;
  src.v.u32 = 77;
  emit("var_hr", 0xFF00, (uint32_t)VariantChangeType(&src, &src, 0, 5), 8);
  emit("var_value", 0xFF00, src.v.u64, 16);
}
