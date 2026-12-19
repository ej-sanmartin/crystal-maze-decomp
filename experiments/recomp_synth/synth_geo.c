// synth_geo.dll: x87 geometry and a COM-style mesh factory. Original code.
#include "rt.h"
#include "synth.h"

#define EXPORT __attribute__((dllexport, noinline, used))
static int32_t g_live_meshes;

static double dsin(double x) { double r; __asm__("fsin" : "=t"(r) : "0"(x)); return r; }
static double dcos(double x) { double r; __asm__("fcos" : "=t"(r) : "0"(x)); return r; }
static double dsqrt(double x) { double r; __asm__("fsqrt" : "=t"(r) : "0"(x)); return r; }
#define DEG2RAD 0.017453292519943295

static int guid_eq(const SGUID* a, const SGUID* b) {
  const uint8_t* p = (const uint8_t*)a;
  const uint8_t* q = (const uint8_t*)b;
  for (int i = 0; i < 16; i++) if (p[i] != q[i]) return 0;
  return 1;
}
static const SGUID kFactory = SYNTH_IID_FACTORY, kMesh = SYNTH_IID_MESH;

static const uint32_t kPalette[6] = {0xffd02020, 0xff20d020, 0xff2020d0,
                                     0xffd0d020, 0xff20d0d0, 0xffd020d0};

static int32_t SC mesh_qi(IMesh* m, const SGUID* iid, void** out) {
  *out = 0;
  if (!guid_eq(iid, &kMesh)) return E_NOINTERFACE_;
  m->refs++;
  *out = m;
  return S_OK_;
}
static uint32_t SC mesh_addref(IMesh* m) { return ++m->refs; }
static uint32_t SC mesh_release(IMesh* m) { return --m->refs; }  // static storage
static uint32_t SC mesh_count(IMesh* m) { return m->kind == 0 ? 6 : 18; }
static void put(SVertex* v, double x, double y, uint32_t c) {
  v->x = (float)x; v->y = (float)y; v->z = 0.5f; v->rhw = 1.0f;
  v->color = c; v->specular = 0; v->tu = 0; v->tv = 0;
}
static uint32_t SC mesh_fill(IMesh* m, SVertex* out, uint32_t cap, float cx, float cy,
                             float scale, float deg) {
  uint32_t n = mesh_count(m);
  if (cap < n) return 0;
  double s = dsin(deg * DEG2RAD), c = dcos(deg * DEG2RAD);
  if (m->kind == 0) {  // square: two triangles, one colour
    static const double q[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    for (int i = 0; i < 6; i++) {
      double px = q[idx[i]][0] * scale, py = q[idx[i]][1] * scale;
      put(&out[i], cx + px * c - py * s, cy + px * s + py * c, kPalette[0]);
    }
  } else {  // hexagon fan: six triangles around the centre
    for (int k = 0; k < 6; k++) {
      double a0 = (60.0 * k) * DEG2RAD, a1 = (60.0 * (k + 1)) * DEG2RAD;
      double p[3][2] = {{0, 0}, {scale * dcos(a0), scale * dsin(a0)},
                        {scale * dcos(a1), scale * dsin(a1)}};
      for (int j = 0; j < 3; j++)
        put(&out[k * 3 + j], cx + p[j][0] * c - p[j][1] * s,
            cy + p[j][0] * s + p[j][1] * c, kPalette[k]);
    }
  }
  return n;
}
static const IMeshVtbl g_mesh_vt = {mesh_qi, mesh_addref, mesh_release, mesh_count, mesh_fill};
static IMesh g_meshes[2] = {{&g_mesh_vt, 0, 0}, {&g_mesh_vt, 0, 1}};

static IMeshFactory g_factory;
static int32_t SC fac_qi(IMeshFactory* f, const SGUID* iid, void** out) {
  *out = 0;
  if (!guid_eq(iid, &kFactory)) return E_NOINTERFACE_;
  f->refs++;
  *out = f;
  return S_OK_;
}
static uint32_t SC fac_addref(IMeshFactory* f) { return ++f->refs; }
static uint32_t SC fac_release(IMeshFactory* f) { return --f->refs; }
static int32_t SC fac_create(IMeshFactory* f, uint32_t kind, IMesh** out) {
  (void)f;
  *out = 0;
  if (kind > 1) return (int32_t)0x80070057;  // E_INVALIDARG
  g_meshes[kind].refs++;
  g_live_meshes++;
  *out = &g_meshes[kind];
  return S_OK_;
}
static const IMeshFactoryVtbl g_fac_vt = {fac_qi, fac_addref, fac_release, fac_create};

EXPORT int32_t geo_query_factory(const SGUID* iid, void** out) {
  g_factory.v = &g_fac_vt;
  return fac_qi(&g_factory, iid, out);
}
// Row-major 4x4 rotation about Z.
EXPORT void geo_matrix_rotz(float deg, float* m) {
  double s = dsin(deg * DEG2RAD), c = dcos(deg * DEG2RAD);
  for (int i = 0; i < 16; i++) m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
  m[0] = (float)c; m[1] = (float)s; m[4] = (float)-s; m[5] = (float)c;
}
EXPORT double geo_length3(double x, double y, double z) { return dsqrt(x * x + y * y + z * z); }
EXPORT int32_t geo_live_meshes(void) { return g_live_meshes; }
// Integer division: b == 0 raises #DE here, inside the DLL.
EXPORT int32_t geo_div(int32_t a, int32_t b) {
  int32_t q;
  __asm__ volatile("cltd; idivl %2" : "=a"(q) : "a"(a), "r"(b) : "edx", "cc");
  return q;
}
int WINAPI_ mod_entry(void* h, uint32_t reason, void* r) { (void)h; (void)reason; (void)r; return 1; }
