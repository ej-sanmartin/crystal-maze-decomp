// Fixture group "crt" (part 5): msvcrt string, ctype, time, path, file and
// environment helpers, resolved with GetProcAddress and compared against
// Wine's msvcrt. Original code.
#include "rt.h"

__declspec(dllimport) DWORD_ WINAPI_ GetTempPathA(DWORD_, char*);
__declspec(dllimport) int WINAPI_ DeleteFileA(const char*);

typedef int (*fn_i)();
static void* g_m;

static void* sym(const char* n) { return GetProcAddress(g_m, n); }

static uint32_t slen(const char* s) {
  uint32_t n = 0;
  while (s[n]) n++;
  return n;
}

static void scpy(char* d, const char* s) {
  while ((*d++ = *s++)) {}
}

static void crt_strings(void) {
  char* (*strdup_)(const char*) = (char* (*)(const char*))sym("_strdup");
  void (*free_)(void*) = (void (*)(void*))sym("free");
  char* d = strdup_("copy me");
  emit_str("crt_strdup", 0, d);
  emit("crt_strdup_distinct", 0, d != 0, 2);
  free_(d);
  char* (*strncat_)(char*, const char*, uint32_t) = (char* (*)(char*, const char*, uint32_t))sym("strncat");
  char b[32];
  scpy(b, "ab");
  emit("crt_strncat_ret", 0, strncat_(b, "cdefg", 3) == b, 2);
  emit_str("crt_strncat_3", 0, b);
  strncat_(b, "XY", 10);
  emit_str("crt_strncat_long", 0, b);
  strncat_(b, "ZZ", 0);
  emit_str("crt_strncat_0", 0, b);
  uint32_t (*wcslen_)(const unsigned short*) = (uint32_t (*)(const unsigned short*))sym("wcslen");
  static const unsigned short w1[] = {'a', 'b', 'c', 0}, w0[] = {0};
  emit("crt_wcslen_3", 0, wcslen_(w1), 8);
  emit("crt_wcslen_0", 0, wcslen_(w0), 8);
  int (*wcsicmp_)(const unsigned short*, const unsigned short*) =
      (int (*)(const unsigned short*, const unsigned short*))sym("_wcsicmp");
  static const unsigned short wu[] = {'A', 'B', 'C', 0}, wl[] = {'a', 'b', 'c', 0},
                              wd[] = {'a', 'b', 'd', 0}, wlong[] = {'a', 'b', 'c', 'd', 0};
  emit("crt_wcsicmp_eq", 0, (uint32_t)wcsicmp_(wu, wl), 8);
  emit("crt_wcsicmp_lt", 0, (uint32_t)wcsicmp_(wl, wd), 8);
  emit("crt_wcsicmp_gt", 0, (uint32_t)wcsicmp_(wd, wl), 8);
  emit("crt_wcsicmp_len", 0, (uint32_t)wcsicmp_(wl, wlong), 8);
  int (*isalpha_)(int) = (int (*)(int))sym("isalpha");
  int (*isalnum_)(int) = (int (*)(int))sym("isalnum");
  uint32_t ha = 0, hn = 0;
  for (int i = 0; i < 256; i++) {
    ha = ha * 31 + (isalpha_(i) != 0);
    hn = hn * 31 + (isalnum_(i) != 0);
  }
  emit("crt_isalpha_table", 0, ha, 8);
  emit("crt_isalnum_table", 0, hn, 8);
}

static void crt_time_env(void) {
  uint32_t (*time_)(uint32_t*) = (uint32_t (*)(uint32_t*))sym("time");
  uint32_t t = 0, t2 = time_(&t);
  emit("crt_time_plausible", 0, t2 > 1700000000u, 2);
  emit("crt_time_out", 0, t == t2 || t == t2 - 1 || t == t2 + 1, 2);
  uint32_t (*clock_)(void) = (uint32_t (*)(void))sym("clock");
  uint32_t k = clock_();
  emit("crt_clock_small", 0, k < 600000u, 2);
  void (*tzset_)(void) = (void (*)(void))sym("_tzset");
  tzset_();
  emit("crt_tzset", 0, 1, 2);
  char* (*getenv_)(const char*) = (char* (*)(const char*))sym("getenv");
  emit("crt_getenv_missing", 0, getenv_("CMR_SURELY_NOT_SET_VAR") == 0, 2);
}

// The "C" locale, as VC6 stream code saves, sets and restores it.
static void crt_locale(void) {
  char* (*setlocale_)(int, const char*) =
      (char* (*)(int, const char*))sym("setlocale");
  emit_str("crt_setlocale_query", 0, setlocale_(0, 0));
  emit_str("crt_setlocale_c", 0, setlocale_(0, "C"));
  emit_str("crt_setlocale_ctype", 2, setlocale_(2, "C"));
  emit("crt_setlocale_badcat", 0, setlocale_(99, "C") == 0, 2);
  uint32_t (*codepage)(void) = (uint32_t (*)(void))sym("___lc_codepage_func");
  emit("crt_lc_codepage", 0, codepage(), 8);
  uint32_t* (*handles)(void) =
      (uint32_t* (*)(void))sym("___lc_handle_func");
  uint32_t* h = handles();
  emit("crt_lc_handles", 0, h[0] | h[1] | h[2] | h[3] | h[4] | h[5], 8);
}

// The same string and memory functions under ucrtbase's name.
static void crt_ucrtbase(void) {
  void* u = LoadLibraryA("ucrtbase.dll");
  uint32_t (*len)(const char*) =
      (uint32_t (*)(const char*))GetProcAddress(u, "strlen");
  void* (*set)(void*, int, uint32_t) =
      (void* (*)(void*, int, uint32_t))GetProcAddress(u, "memset");
  void* (*copy)(void*, const void*, uint32_t) =
      (void* (*)(void*, const void*, uint32_t))GetProcAddress(u, "memcpy");
  void* (*move)(void*, const void*, uint32_t) =
      (void* (*)(void*, const void*, uint32_t))GetProcAddress(u, "memmove");
  int (*cmp)(const void*, const void*, uint32_t) =
      (int (*)(const void*, const void*, uint32_t))GetProcAddress(u, "memcmp");
  char* (*chr)(const char*, int) =
      (char* (*)(const char*, int))GetProcAddress(u, "strchr");
  char* (*dup)(const char*) =
      (char* (*)(const char*))GetProcAddress(u, "_strdup");
  char b[16];
  set(b, 'x', 6);
  b[6] = 0;
  copy(b, "abc", 3);
  move(b + 1, b, 4);
  emit_str("crt_ucrt_memory", 0, b);
  emit("crt_ucrt_strlen", 0, len(b), 8);
  emit("crt_ucrt_memcmp", 0, cmp(b, b, 6) == 0, 2);
  emit("crt_ucrt_strchr", 0, (uint32_t)(chr(b, 'b') - b), 8);
  emit_str("crt_ucrt_strdup", 0, dup("copy"));
}

static void split(const char* path, int use_all) {
  int (*sp)(const char*, char*, char*, char*, char*) = (int (*)(const char*, char*, char*, char*, char*))sym("_splitpath");
  char dr[16], di[260], fn[260], ex[260];
  char name[32];
  scpy(dr, "?");
  scpy(di, "?");
  scpy(fn, "?");
  scpy(ex, "?");
  scpy(name, "crt_splitpath_");
  uint32_t n = slen(name);
  name[n] = (char)('a' + use_all);
  name[n + 1] = 0;
  sp(path, dr, di, fn, ex);
  char all[600];
  scpy(all, "[");
  char* p = all + 1;
  const char* parts[4] = {dr, di, fn, ex};
  for (int i = 0; i < 4; i++) {
    scpy(p, parts[i]);
    p += slen(p);
    *p++ = '|';
  }
  *p = 0;
  emit_str(name, 0, all);
}

static void crt_paths(void) {
  split("C:\\dir\\sub\\file.txt", 0);
  split("file", 1);
  split("dir/file.tar.gz", 2);
  split("C:file.c", 3);
  split("\\\\server\\share\\x.y", 4);
  split(".hidden", 5);
  split("dir\\", 6);
  split("a.b\\c", 7);
  int (*sp)(const char*, char*, char*, char*, char*) = (int (*)(const char*, char*, char*, char*, char*))sym("_splitpath");
  char fn[64];
  scpy(fn, "?");
  sp("x:\\d\\name.ext", 0, 0, fn, 0);
  emit_str("crt_splitpath_nullouts", 0, fn);

  int (*mk)(char*, const char*, const char*, const char*, const char*) = (int (*)(char*, const char*, const char*, const char*, const char*))sym("_makepath");
  char out[300];
  mk(out, "C", "dir\\sub", "file", "txt");
  emit_str("crt_makepath_a", 0, out);
  mk(out, "D:", "dir/", "file", ".ext");
  emit_str("crt_makepath_b", 0, out);
  mk(out, 0, 0, "file", 0);
  emit_str("crt_makepath_c", 0, out);
  mk(out, "", "\\", "", "e");
  emit_str("crt_makepath_d", 0, out);
  mk(out, "c", "a", 0, 0);
  emit_str("crt_makepath_e", 0, out);
}

static void crt_files(void) {
  int (*unlink_)(const char*) = (int (*)(const char*))sym("_unlink");
  int (*stat_)(const char*, void*) = (int (*)(const char*, void*))sym("_stat");
  void* (*fopen_)(const char*, const char*) = (void* (*)(const char*, const char*))sym("fopen");
  int (*fclose_)(void*) = (int (*)(void*))sym("fclose");
  uint32_t (*fwrite_)(const void*, uint32_t, uint32_t, void*) = (uint32_t (*)(const void*, uint32_t, uint32_t, void*))sym("fwrite");
  int* (*errno_)(void) = (int* (*)(void))sym("_errno");
  char dir[300], path[300], exe[300];
  uint32_t n = GetTempPathA(260, dir);
  scpy(path, dir);
  scpy(path + n, "cmr_crt_misc.dat");
  scpy(exe, dir);
  scpy(exe + n, "cmr_crt_misc.exe");
  void* f = fopen_(path, "wb");
  fwrite_("12345", 1, 5, f);
  fclose_(f);
  f = fopen_(exe, "wb");
  fwrite_("MZ", 1, 2, f);
  fclose_(f);
  uint32_t st[10];
  for (int i = 0; i < 10; i++) st[i] = 0xDEADBEEF;
  emit("crt_stat_ret", 0, (uint32_t)stat_(path, st), 8);
  emit("crt_stat_dev", 0, st[0], 8);
  emit("crt_stat_ino_mode", 0, st[1], 8);  // ino (low), mode (high)
  emit("crt_stat_nlink_uid", 0, st[2], 8);
  emit("crt_stat_gid", 0, st[3] & 0xFFFF, 8);
  emit("crt_stat_rdev", 0, st[4], 8);
  emit("crt_stat_size", 0, st[5], 8);
  emit("crt_stat_time_nonzero", 0, st[6] != 0 && st[7] != 0 && st[8] != 0, 2);
  stat_(exe, st);
  emit("crt_stat_exe_mode", 0, st[1] >> 16, 8);
  emit("crt_stat_exe_size", 0, st[5], 8);
  char dirnoslash[300];
  scpy(dirnoslash, dir);
  dirnoslash[n - 1] = 0;
  emit("crt_stat_dir_ret", 0, (uint32_t)stat_(dirnoslash, st), 8);
  emit("crt_stat_dir_mode", 0, st[1] >> 16, 8);
  *errno_() = 0;
  emit("crt_stat_missing_ret", 0, (uint32_t)stat_("C:\\cmr\\no\\such\\file", st), 8);
  emit("crt_stat_missing_errno", 0, (uint32_t)*errno_(), 8);
  emit("crt_unlink_ret", 0, (uint32_t)unlink_(path), 8);
  *errno_() = 0;
  emit("crt_unlink_again_ret", 0, (uint32_t)unlink_(path), 8);
  emit("crt_unlink_again_errno", 0, (uint32_t)*errno_(), 8);
  unlink_(exe);

  char* (*getcwd_)(char*, int) = (char* (*)(char*, int))sym("_getcwd");
  char cwd[300];
  emit("crt_getcwd_ret", 0, getcwd_(cwd, 300) == cwd, 2);
  emit("crt_getcwd_drive", 0, cwd[1] == ':' && cwd[2] == '\\', 2);
  *errno_() = 0;
  emit("crt_getcwd_small_ret", 0, getcwd_(cwd, 2) == 0, 2);
  emit("crt_getcwd_small_errno", 0, (uint32_t)*errno_(), 8);
  char* heap = getcwd_(0, 0);
  emit("crt_getcwd_alloc", 0, heap != 0 && heap[1] == ':', 2);
}

// __iob_func returns the address of the stdio table, stable across calls.
static void crt_iob(void) {
  char* (*iob)(void) = (char* (*)(void))sym("__iob_func");
  emit("crt_iob_func_present", 0, iob != 0, 2);
  if (!iob) return;
  emit("crt_iob_func_nonnull", 0, iob() != 0, 2);
  emit("crt_iob_func_stable", 0, iob() == iob(), 2);
}

void run_crt_misc(void) {
  g_m = LoadLibraryA("msvcrt.dll");
  crt_strings();
  crt_time_env();
  crt_locale();
  crt_ucrtbase();
  crt_paths();
  crt_files();
  crt_iob();
}
