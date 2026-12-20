// Synthetic app, "core" group and entry point: dynamic module loading,
// COM-style objects across modules, x87 maths, file I/O and config
// persistence through callbacks, and SEH (software and hardware exceptions
// unwinding across module boundaries). Original code.
#include "../recomp_fixtures/seh_x86.h"
#include "synth.h"

__declspec(dllimport) DWORD_ WINAPI_ GetLastError(void);
void run_gfx(void);
void run_audio(void);
void run_demo(void);
void run_unimplemented(void);
void run_unhandled(void);
void run_cxx(void);
void throw_int(int v);  // grp_cxx.c

__attribute__((naked, used)) void resume_to(void) { __asm__ volatile("jmp *%eax"); }

typedef int32_t (*qf_fn)(const SGUID*, void**);
typedef void (*matrix_fn)(float, float*);
typedef double (*len_fn)(double, double, double);
typedef int32_t (*save_fn)(const char*, const SynthConfig*);
typedef int32_t (*each_fn)(const char*, line_cb, void*);
typedef int32_t (*path_fn)(const char*);
typedef void (*raise_fn)(uint32_t);
typedef int32_t (*div_fn)(int32_t, int32_t);

static void* g_geo;
static void* g_io;
static qf_fn geo_query_factory;
static matrix_fn geo_matrix_rotz;
static len_fn geo_length3;
static div_fn geo_div;
static save_fn io_save_config;
static each_fn io_for_each_line;
static path_fn io_file_size, io_delete;
static raise_fn io_raise;
static const char kCfg[] = "synth.cfg";

static int32_t iround(double v) {
  int32_t q;
  __asm__("fistpl %0" : "=m"(q) : "t"(v) : "st");
  return q;
}
static uint64_t dbits(double d) { union { double d; uint64_t u; } c; c.d = d; return c.u; }
static int guid_is(const SGUID* a, const SGUID* b) { return fnv(a, 16) == fnv(b, 16); }

// Loads both DLLs by name, as the retail game loads its engine modules.
static void load_modules(void) {
  g_geo = LoadLibraryA("synth_geo.dll");
  g_io = LoadLibraryA("synth_io.dll");
  emit("mod_load", 0, (g_geo != 0) | ((g_io != 0) << 1), 2);
  emit("mod_load_twice_same", 0, LoadLibraryA("synth_geo.dll") == g_geo, 2);
  emit("mod_load_missing", 0, LoadLibraryA("no_such_synth_module.dll") == 0, 2);
  geo_query_factory = (qf_fn)GetProcAddress(g_geo, "geo_query_factory");
  geo_matrix_rotz = (matrix_fn)GetProcAddress(g_geo, "geo_matrix_rotz");
  geo_length3 = (len_fn)GetProcAddress(g_geo, "geo_length3");
  geo_div = (div_fn)GetProcAddress(g_geo, "geo_div");
  io_save_config = (save_fn)GetProcAddress(g_io, "io_save_config");
  io_for_each_line = (each_fn)GetProcAddress(g_io, "io_for_each_line");
  io_file_size = (path_fn)GetProcAddress(g_io, "io_file_size");
  io_delete = (path_fn)GetProcAddress(g_io, "io_delete");
  io_raise = (raise_fn)GetProcAddress(g_io, "io_raise");
  emit("mod_getproc_all", 0,
       geo_query_factory && geo_matrix_rotz && geo_length3 && geo_div &&
           io_save_config && io_for_each_line && io_file_size && io_delete && io_raise, 2);
  emit("mod_getproc_missing", 0, GetProcAddress(g_geo, "nothing_here") == 0, 2);
}

static void run_com(void) {
  const SGUID fid = SYNTH_IID_FACTORY, mid = SYNTH_IID_MESH;
  IMeshFactory* f = 0;
  emit("com_query_factory", 0, (uint32_t)geo_query_factory(&fid, (void**)&f), 8);
  emit("com_factory_refs", 0, f->v->AddRef(f) * 16 + f->v->Release(f), 8);
  void* other = 0;
  emit("com_factory_qi_bad", 0, (uint32_t)f->v->QueryInterface(f, &mid, &other), 8);
  emit("com_factory_qi_null_out", 0, other == 0, 2);
  IMesh* m[3] = {0, 0, 0};
  emit("com_create_bad_kind", 0, (uint32_t)f->v->CreateMesh(f, 7, &m[2]), 8);
  for (uint32_t k = 0; k < 2; k++) {
    emit("com_create", k, (uint32_t)f->v->CreateMesh(f, k, &m[k]), 8);
    emit("com_vertex_count", k, m[k]->v->GetVertexCount(m[k]), 8);
    SVertex v[18];
    uint32_t n = m[k]->v->Fill(m[k], v, 18, 100.0f, 80.0f, 40.0f, 15.0f);
    uint32_t q[18 * 3];
    for (uint32_t i = 0; i < n; i++) {  // 1/16 pixel units: robust to 1 ulp
      q[i * 3] = (uint32_t)iround(v[i].x * 16.0);
      q[i * 3 + 1] = (uint32_t)iround(v[i].y * 16.0);
      q[i * 3 + 2] = v[i].color;
    }
    emit("com_fill_count", k, n, 8);
    emit("com_fill_hash", k, fnv(q, n * 12), 16);
    emit("com_fill_too_small", k, m[k]->v->Fill(m[k], v, 2, 0, 0, 1, 0), 8);
    IMesh* again = 0;
    emit("com_mesh_qi_refs", k, (uint32_t)m[k]->v->QueryInterface(m[k], &mid, (void**)&again), 8);
    emit("com_mesh_same_ptr", k, again == m[k], 2);
    emit("com_mesh_release", k, again->v->Release(again), 8);
  }
  emit("com_factory_release", 0, f->v->Release(f), 8);
}

static void run_fp(void) {
  static const float angles[] = {0, 30, 45, 60, 90, 135, 180, 270, -45};
  for (unsigned a = 0; a < sizeof angles / sizeof angles[0]; a++) {
    float m[16];
    geo_matrix_rotz(angles[a], m);
    int32_t q[16];
    for (int i = 0; i < 16; i++) q[i] = iround(m[i] * 4096.0);
    emit("fp_rotz_hash", a, fnv(q, sizeof q), 16);
  }
  emit("fp_length_3_4_12", 0, dbits(geo_length3(3, 4, 12)), 16);
  emit("fp_length_1_2_2", 0, dbits(geo_length3(1, 2, 2)), 16);
  emit("fp_length_111", 0, dbits(geo_length3(1, 1, 1)), 16);
}

static SynthConfig g_cfg;
static uint32_t g_lines_seen;
// Cross-module callback: the DLL calls this once per config line.
static void SC on_line(const char* line, void* user) {
  SynthConfig* c = (SynthConfig*)user;
  const char* eq = line;
  while (*eq && *eq != '=') eq++;
  if (!*eq) return;
  uint32_t v = 0;
  for (const char* p = eq + 1; *p >= '0' && *p <= '9'; p++) v = v * 10 + (uint32_t)(*p - '0');
  const uint32_t klen = (uint32_t)(eq - line);
  g_lines_seen++;
  if (klen == 5 && line[0] == 'w') c->width = v;
  else if (klen == 6 && line[0] == 'h') c->height = v;
  else if (klen == 6 && line[0] == 'v') c->volume = v;
  else if (klen == 4) {
    uint32_t i = 0;
    for (const char* p = eq + 1; *p && i < 15; p++) c->name[i++] = *p;
    c->name[i] = 0;
  }
}
static uint64_t cfg_hash(const SynthConfig* c) {
  return fnv(c, 12) ^ fnv(c->name, 16);
}
static void run_config(void) {
  SynthConfig c = {256, 256, 70, "Synth"};
  emit("cfg_save", 0, (uint32_t)io_save_config(kCfg, &c), 8);
  emit("cfg_size", 0, (uint32_t)io_file_size(kCfg), 8);
  SynthConfig r;
  r.width = r.height = r.volume = 0;
  for (int i = 0; i < 16; i++) r.name[i] = 0;
  g_lines_seen = 0;
  emit("cfg_lines", 0, (uint32_t)io_for_each_line(kCfg, on_line, &r), 8);
  emit("cfg_callbacks", 0, g_lines_seen, 8);
  emit("cfg_roundtrip", 0, cfg_hash(&c) == cfg_hash(&r), 2);
  emit("cfg_loaded", 0, ((uint64_t)r.width << 40) | ((uint64_t)r.height << 16) | r.volume, 16);
  c.volume = 35;  // persistence: change, save, load again
  c.name[0] = 'M';
  io_save_config(kCfg, &c);
  r.volume = 0;
  r.name[0] = 0;
  io_for_each_line(kCfg, on_line, &r);
  emit("cfg_updated", 0, cfg_hash(&c) == cfg_hash(&r), 2);
  emit("cfg_updated_volume", 0, r.volume, 8);
  emit("cfg_size_updated", 0, (uint32_t)io_file_size(kCfg), 8);
}
static void run_config_cleanup(void) {
  emit("cfg_delete", 0, (uint32_t)io_delete(kCfg), 8);
  emit("cfg_size_deleted", 0, (uint32_t)io_file_size(kCfg), 8);
  emit("cfg_lines_deleted", 0, (uint32_t)io_for_each_line(kCfg, on_line, &g_cfg), 8);
}

// ---------------------------------------------------------------- SEH
static uint32_t g_code, g_flags, g_nparams, g_info0, g_unwinds;
static NOINLINE int __attribute__((cdecl)) h_msvc(exrec* er, frame* f, void* ctx, void* disp) {
  (void)ctx; (void)disp;
  if (er->flags & 6) { g_unwinds++; return 1; }
  g_code = er->code; g_flags = er->flags; g_nparams = er->nparams;
  g_info0 = er->nparams > 0 ? er->info[0] : 0;
  seh_unwind_resume(er, f);
  return 0;
}
static volatile int g_never;
static NOINLINE uint32_t touch(volatile uint32_t* p) { return *p; }
static void SC on_line_raise(const char* line, void* user) {
  (void)line; (void)user;
  io_raise(0xBEEF);  // raised two module crossings below the handler
}
static const char* g_tag;  // a global: registers are lost across a resume
static void report(uint32_t status) {
  const char* tag = g_tag;
  char name[32];
  int n = 0;
  for (const char* s = "seh_"; *s;) name[n++] = *s++;
  for (const char* s = tag; *s;) name[n++] = *s++;
  name[n] = 0;
  emit(name, 0, status, 8);
  emit(name, 1, ((uint64_t)g_code << 32) | g_nparams, 16);
  emit(name, 2, ((uint64_t)g_info0 << 32) | (g_flags & 1), 16);
  emit(name, 3, g_unwinds, 8);
}
static NOINLINE void case_seh(const char* tag, int what) {
  frame f;
  volatile uint32_t status = 0;
  g_tag = tag;
  g_code = g_flags = g_nparams = g_info0 = g_unwinds = 0;
  install(&f, h_msvc, &&recovered);
  if (g_never) goto *f.resume;  // makes `recovered` an indirect-branch target
  if (what == 0) io_raise(0x1234);
  else if (what == 1) status = (uint32_t)geo_div(100, 0);
  else if (what == 2) status = touch((volatile uint32_t*)0x10);
  else if (what == 3) io_for_each_line(kCfg, on_line_raise, &g_cfg);
  set_fs0(f.prev);
  report(0xFFFF);  // no exception was raised
  return;
recovered:
  set_fs0(f.prev);
  report(0xEE);
}
static void run_seh(void) {
  SynthConfig c = {1, 2, 3, "x"};
  io_save_config(kCfg, &c);  // case 3 reads it back
  case_seh("software_in_dll", 0);
  case_seh("divide_in_dll", 1);
  case_seh("null_read_in_exe", 2);
  case_seh("raise_in_callback", 3);
  case_seh("none", 4);
  io_delete(kCfg);
}

// The records suites: every group unless one is named.
static void start_records(void) {
  const int all = !(has_arg(" core") || has_arg(" gfx") || has_arg(" audio") ||
                    has_arg(" cxx"));
  if (all || has_arg(" core")) {
    load_modules();
    run_com();
    run_fp();
    run_config();
    run_seh();
    run_config_cleanup();
  }
  if (all || has_arg(" cxx")) run_cxx();  // grp_cxx.c (recomp_fixtures)
  if (all || has_arg(" audio")) run_audio();
  if (all || has_arg(" gfx")) run_gfx();
}

void synth_start(void) {
  // Groups that are not part of the records suites (synth_demo.c,
  // synth_diag.c); with none of their tokens the behaviour is unchanged.
  if (has_arg(" cxxfatal")) throw_int(1);  // no handler: reported fatal
  else if (has_arg(" demo")) run_demo();
  else if (has_arg(" unimplemented")) run_unimplemented();
  else if (has_arg(" unhandled")) run_unhandled();
  else start_records();
  ExitProcess(0);
}
