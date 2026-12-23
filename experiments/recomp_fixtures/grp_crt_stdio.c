// Fixture group "crt" (part 4): msvcrt printf and scanf families, getc,
// ungetc and _iob, resolved with GetProcAddress and compared against Wine's
// msvcrt. Original code.
#include "rt.h"

__declspec(dllimport) DWORD_ WINAPI_ GetTempPathA(DWORD_, char*);
__declspec(dllimport) int WINAPI_ DeleteFileA(const char*);

typedef int (*sprintf_fn)(char*, const char*, ...);
typedef int (*vsprintf_fn)(char*, const char*, __builtin_va_list);
typedef int (*sscanf_fn)(const char*, const char*, ...);

static void scopy2(char* d, const char* s) {
  while ((*d++ = *s++)) {}
}

// One sprintf call: records the text and the length.
#define SP(NAME, FMT, ...)                                         \
  do {                                                             \
    char buf[256];                                                 \
    int n = sprintf_((char*)buf, FMT, __VA_ARGS__);                \
    emit_str("crt_sprintf_" NAME, 0, buf);                         \
    emit("crt_sprintf_" NAME "_len", 0, (uint32_t)n, 8);           \
  } while (0)

static void crt_sprintf(void* m) {
  sprintf_fn sprintf_ = (sprintf_fn)GetProcAddress(m, "sprintf");
  SP("d", "[%d|%5d|%-5d|%05d|%+d|% d]", -42, 42, 42, 42, 42, 42);
  SP("u", "[%u|%x|%X|%#x|%o|%#o]", 4000000000u, 255, 255, 255, 8, 8);
  SP("hd", "[%hd|%hu|%ld|%lu|%li]", 70000, 70000, -5, 5u, 7);
  SP("i64", "[%I64d|%I64u|%I64x]", (long long)-1234567890123LL,
     (unsigned long long)12345678901234ULL, (unsigned long long)0xABCDEF012345ULL);
  SP("c", "[%c|%3c|%-3c]", 'a', 'b', 'c');
  SP("s", "[%s|%8s|%-8s|%.2s|%8.3s]", "hello", "abc", "abc", "xyz", "wxyz");
  SP("snull", "[%s]", (const char*)0);
  SP("f", "[%f|%.2f|%8.3f|%-8.1f|%08.2f|%+.1f]", 3.14159, 3.14159, 3.14159, 2.5, -2.5, 2.25);
  SP("f_big", "[%f|%.0f]", 1e20, 2.5);
  SP("e", "[%e|%.2E|%12.4e]", 12345.6789, 0.000123, 1e100);
  SP("tie0", "[%.0f|%.0f|%.0f|%.0f|%.0f]", 0.5, 1.5, 2.5, 3.5, -2.5);
  SP("tie1", "[%.1f|%.1f|%.2f|%.3f]", 0.25, 0.75, 1.125, 2.0625);
  SP("tie_e", "[%.2e|%.0e|%.1E]", 1.125, 2.5, 0.375);
  SP("tie_g", "[%.3g|%.1g|%g]", 2.125, 2.5, 0.5);
  SP("e_exp", "[%e|%e]", 1e-5, 1.5e300);
  SP("g", "[%g|%g|%g|%G|%.3g]", 100000.0, 1000000.0, 0.0001, 1e-10, 3.14159);
  SP("pct", "[100%%|%d%%]", 5);
  SP("star", "[%*d|%-*d|%.*f]", 6, 42, 6, 42, 2, 3.14159);
  SP("p", "[%p]", (void*)0x1234ABCD);
  SP("ls", "[%ls|%hs]", L"wide", "narrow");
  SP("mix", "%s=%d (%x) %5.2f%%", "key", 17, 255, 99.5);
  SP("empty", "%s", "");
  SP("long", "%d %d %d %d %d %d %d %d", 1, 2, 3, 4, 5, 6, 7, 8);
  SP("dbl_int", "%d %f %d %f", 1, 1.5, 2, 2.5);
}

static int vsp(vsprintf_fn f, char* buf, const char* fmt, ...) {
  __builtin_va_list ap;
  __builtin_va_start(ap, fmt);
  int n = f(buf, fmt, ap);
  __builtin_va_end(ap);
  return n;
}

// Room for the NUL, exactly full, truncated, and the length-only call.
typedef int (*vsnprintf_fn)(char*, unsigned, const char*, __builtin_va_list);
static int vsn(vsnprintf_fn f, char* buf, unsigned n, const char* fmt, ...) {
  __builtin_va_list ap;
  __builtin_va_start(ap, fmt);
  const int r = f(buf, n, fmt, ap);
  __builtin_va_end(ap);
  return r;
}

static void crt_vsnprintf(void* m) {
  vsnprintf_fn f = (vsnprintf_fn)GetProcAddress(m, "_vsnprintf");
  static const unsigned kCount[3] = {8, 5, 3};
  static const char* const kName[3] = {
      "crt_vsnprintf_room", "crt_vsnprintf_full", "crt_vsnprintf_cut"};
  for (int i = 0; i < 3; i++) {
    char buf[16];
    for (int j = 0; j < 15; j++) buf[j] = '#';
    buf[15] = 0;
    const int r = vsn(f, buf, kCount[i], "%d!", 1234);
    emit_str(kName[i], (uint32_t)kCount[i], buf);
    emit("crt_vsnprintf_ret", (uint32_t)kCount[i], (uint32_t)r, 8);
  }
  emit("crt_vsnprintf_length", 0, (uint32_t)vsn(f, 0, 0, "%d!", 1234), 8);
  char nt[16];
  vsn((vsnprintf_fn)GetProcAddress(LoadLibraryA("ntdll.dll"), "_vsnprintf"),
      nt, sizeof nt, "%s=%x", "nt", 255);
  emit_str("crt_ntdll_vsnprintf", 0, nt);
}

static void crt_vsprintf(void* m) {
  vsprintf_fn vs = (vsprintf_fn)GetProcAddress(m, "vsprintf");
  char buf[128];
  int n = vsp(vs, buf, "%s:%d:%.3f:%I64d", "va", 7, 0.5, (long long)1 << 40);
  emit_str("crt_vsprintf", 0, buf);
  emit("crt_vsprintf_len", 0, (uint32_t)n, 8);
}

#define SS(NAME, STR, FMT, ...)                                               \
  do {                                                                        \
    int n = sscanf_(STR, FMT, __VA_ARGS__);                                   \
    emit("crt_sscanf_" NAME "_ret", 0, (uint32_t)n, 8);                       \
  } while (0)

static void crt_sscanf(void* m) {
  sscanf_fn sscanf_ = (sscanf_fn)GetProcAddress(m, "sscanf");
  int a = -1, b = -1, c = -1;
  unsigned u = 7;
  SS("d", "12 -34 56", "%d %d %d", &a, &b, &c);
  emit("crt_sscanf_d_vals", 0, fnv(&a, 4) ^ fnv(&b, 4) ^ fnv(&c, 4), 16);
  a = b = -1;
  SS("partial", "12 xyz", "%d %d", &a, &b);
  emit("crt_sscanf_partial_vals", 0, (uint32_t)a * 1000u + (uint32_t)b, 8);
  a = -1;
  SS("empty", "", "%d", &a);
  SS("blank", "   ", "%d", &a);
  SS("nomatch", "abc", "%d", &a);
  SS("hex", "ff 0x1A 077", "%x %x %o", &a, &b, &c);
  emit("crt_sscanf_hex_vals", 0, (uint32_t)(a * 1000000 + b * 1000 + c), 8);
  SS("i", "0x10 010 10", "%i %i %i", &a, &b, &c);
  emit("crt_sscanf_i_vals", 0, (uint32_t)(a * 10000 + b * 100 + c), 8);
  SS("u", "4000000000", "%u", &u);
  emit("crt_sscanf_u_val", 0, u, 8);
  float f = 0;
  double d = 0;
  SS("fl", "3.5 -2.25e2", "%f %lf", &f, &d);
  emit("crt_sscanf_fl_f", 0, *(uint32_t*)&f, 8);
  emit("crt_sscanf_fl_d", 0, *(uint64_t*)&d, 16);
  SS("fl_noexp", "1e+ 7", "%lf", &d);
  emit("crt_sscanf_fl_noexp_d", 0, *(uint64_t*)&d, 16);
  char s1[32] = "", s2[32] = "";
  SS("s", "  hello world", "%s %s", s1, s2);
  emit_str("crt_sscanf_s1", 0, s1);
  emit_str("crt_sscanf_s2", 0, s2);
  SS("sw", "abcdefgh", "%3s%s", s1, s2);
  emit_str("crt_sscanf_sw1", 0, s1);
  emit_str("crt_sscanf_sw2", 0, s2);
  char ch[4] = {'x', 'x', 'x', 'x'};
  SS("c", " ab", "%c%c", &ch[0], &ch[1]);
  emit("crt_sscanf_c_vals", 0, (uint32_t)(uint8_t)ch[0] * 256u + (uint8_t)ch[1], 8);
  SS("set", "abc123 rest", "%[a-z]%d", s1, &a);
  emit_str("crt_sscanf_set_s", 0, s1);
  emit("crt_sscanf_set_d", 0, (uint32_t)a, 8);
  SS("negset", "key=value", "%[^=]=%s", s1, s2);
  emit_str("crt_sscanf_negset_k", 0, s1);
  emit_str("crt_sscanf_negset_v", 0, s2);
  int pos = -1;
  SS("n", "ab 12", "%s %d%n", s1, &a, &pos);
  emit("crt_sscanf_n_pos", 0, (uint32_t)pos, 8);
  SS("lit", "x=5,y=6", "x=%d,y=%d", &a, &b);
  emit("crt_sscanf_lit_vals", 0, (uint32_t)(a * 100 + b), 8);
  a = 99;
  SS("lit_miss", "x:5", "x=%d", &a);
  emit("crt_sscanf_lit_miss_val", 0, (uint32_t)a, 8);
  a = 99;
  SS("skip", "1 2 3", "%*d %d", &a);
  emit("crt_sscanf_skip_val", 0, (uint32_t)a, 8);
  SS("width", "123456", "%3d%d", &a, &b);
  emit("crt_sscanf_width_vals", 0, (uint32_t)(a * 1000 + b), 8);
  short h = 0;
  SS("h", "70000", "%hd", &h);
  emit("crt_sscanf_h_val", 0, (uint16_t)h, 8);
  long long ll = 0;
  SS("i64", "-123456789012", "%I64d", &ll);
  emit("crt_sscanf_i64_val", 0, (uint64_t)ll, 16);
  SS("pct", "50%", "%d%%", &a);
}

typedef void* (*fopen_fn)(const char*, const char*);
typedef int (*fclose_fn)(void*);
typedef int (*fprintf_fn)(void*, const char*, ...);
typedef int (*fscanf_fn)(void*, const char*, ...);
typedef int (*getc_fn)(void*);
typedef int (*ungetc_fn)(int, void*);
typedef int (*printf_fn)(const char*, ...);

static void crt_streams(void* m) {
  fopen_fn fopen_ = (fopen_fn)GetProcAddress(m, "fopen");
  fclose_fn fclose_ = (fclose_fn)GetProcAddress(m, "fclose");
  fprintf_fn fprintf_ = (fprintf_fn)GetProcAddress(m, "fprintf");
  fscanf_fn fscanf_ = (fscanf_fn)GetProcAddress(m, "fscanf");
  getc_fn getc_ = (getc_fn)GetProcAddress(m, "getc");
  ungetc_fn ungetc_ = (ungetc_fn)GetProcAddress(m, "ungetc");
  printf_fn printf_ = (printf_fn)GetProcAddress(m, "printf");
  char* iob = (char*)GetProcAddress(m, "_iob");
  emit("crt_iob_present", 0, iob != 0, 2);
  emit("crt_iob_stride", 0, 1, 2);
  emit("crt_printf_empty", 0, (uint32_t)printf_(""), 8);
  emit("crt_fprintf_stdout_empty", 0, (uint32_t)fprintf_(iob + 32, ""), 8);

  char path[300];
  uint32_t n = (uint32_t)GetTempPathA(260, path);
  scopy2(path + n, "cmr_crt_stdio.txt");
  void* f = fopen_(path, "w");
  emit("crt_fprintf_ret", 0, (uint32_t)fprintf_(f, "%d %s\n%.1f x\n", 12, "ab", 0.5), 8);
  fclose_(f);
  f = fopen_(path, "r");
  int a = 0;
  char s[32] = "";
  emit("crt_fscanf_ret", 0, (uint32_t)fscanf_(f, "%d %s", &a, s), 8);
  emit("crt_fscanf_vals", 0, (uint32_t)a, 8);
  emit_str("crt_fscanf_s", 0, s);
  emit("crt_getc_nl", 0, (uint32_t)getc_(f), 8);  // the \n (text mode)
  emit("crt_getc_digit", 0, (uint32_t)getc_(f), 8);
  emit("crt_ungetc", 0, (uint32_t)ungetc_('0', f), 8);
  emit("crt_getc_after_ungetc", 0, (uint32_t)getc_(f), 8);
  for (int i = 0; i < 8; i++) getc_(f);
  emit("crt_getc_eof", 0, (uint32_t)getc_(f), 8);
  fclose_(f);
  DeleteFileA(path);
}

// ucrtbase's printf entry points as a 32-bit caller passes them: a 64-bit
// options argument first, then pointers and sizes of 4 bytes.
static void crt_ucrt_printf(void) {
  void* u = LoadLibraryA("ucrtbase.dll");
  typedef int (*vsprintf_t)(uint64_t, char*, unsigned, const char*, void*,
                            __builtin_va_list);
  typedef int (*vsnprintf_s_t)(uint64_t, char*, unsigned, unsigned,
                               const char*, void*, __builtin_va_list);
  typedef int (*vfprintf_t)(uint64_t, void*, const char*, void*,
                            __builtin_va_list);
  vsprintf_t sp =
      (vsprintf_t)GetProcAddress(u, "__stdio_common_vsprintf");
  vsprintf_t sp_s =
      (vsprintf_t)GetProcAddress(u, "__stdio_common_vsprintf_s");
  vsnprintf_s_t snp_s =
      (vsnprintf_s_t)GetProcAddress(u, "__stdio_common_vsnprintf_s");
  vfprintf_t fp = (vfprintf_t)GetProcAddress(u, "__stdio_common_vfprintf");
  fopen_fn fopen_ = (fopen_fn)GetProcAddress(u, "fopen");
  fclose_fn fclose_ = (fclose_fn)GetProcAddress(u, "fclose");
  unsigned (*fread_)(void*, unsigned, unsigned, void*) =
      (unsigned (*)(void*, unsigned, unsigned, void*))GetProcAddress(u,
                                                                     "fread");
  // One va_list shared by the calls: an int, a string and a double.
  struct {
    int i;
    const char* s;
    double d;
  } args = {42, "ok", 2.5};
  __builtin_va_list ap = (__builtin_va_list)&args;
  const char* fmt = "%d %s %.2f";
  char b[64];
  emit("crt_ucrt_vsprintf_ret", 0,
       (uint32_t)sp(2, b, sizeof b, fmt, 0, ap), 8);
  emit_str("crt_ucrt_vsprintf", 0, b);
  emit("crt_ucrt_vsprintf_cut_ret", 0, (uint32_t)sp(2, b, 5, fmt, 0, ap), 8);
  emit_str("crt_ucrt_vsprintf_cut", 0, b);
  emit("crt_ucrt_vsprintf_s_ret", 0,
       (uint32_t)sp_s(0, b, sizeof b, fmt, 0, ap), 8);
  emit_str("crt_ucrt_vsprintf_s", 0, b);
  emit("crt_ucrt_vsnprintf_s_ret", 0,
       (uint32_t)snp_s(0, b, 6, 0xFFFFFFFFu, fmt, 0, ap), 8);
  emit_str("crt_ucrt_vsnprintf_s", 0, b);

  char path[300];
  uint32_t n = (uint32_t)GetTempPathA(260, path);
  scopy2(path + n, "cmr_ucrt_stdio.txt");
  void* f = fopen_(path, "w");
  emit("crt_ucrt_vfprintf_ret", 0, (uint32_t)fp(0, f, fmt, 0, ap), 8);
  fclose_(f);
  f = fopen_(path, "r");
  const unsigned got = fread_(b, 1, sizeof b - 1, f);
  b[got] = 0;
  emit_str("crt_ucrt_vfprintf", 0, b);
  fclose_(f);
  DeleteFileA(path);
}

void run_crt_stdio(void) {
  void* m = LoadLibraryA("msvcrt.dll");
  crt_sprintf(m);
  crt_vsprintf(m);
  crt_vsnprintf(m);
  crt_sscanf(m);
  crt_streams(m);
  crt_ucrt_printf();
}
