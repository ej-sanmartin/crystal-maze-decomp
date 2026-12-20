// Fixture group: generic Win32/CRT API behaviour that has exact documented
// semantics (profile files, registry enumeration, GUID strings, task
// memory, small user32/kernel32 string and rectangle helpers, msvcrt string
// and integer functions, the x87 control word). Every result is a record
// compared against Wine's. Original code.
#include "rt.h"

typedef unsigned short WCHAR_;
typedef struct { int32_t l, t, r, b; } RECT_;

__declspec(dllimport) void* WINAPI_ CreateFileA(const char*, DWORD_, DWORD_, void*, DWORD_, DWORD_, void*);
__declspec(dllimport) int WINAPI_ CloseHandle(void*);
__declspec(dllimport) int WINAPI_ DeleteFileA(const char*);
__declspec(dllimport) int WINAPI_ lstrlenW(const WCHAR_*);
__declspec(dllimport) DWORD_ WINAPI_ GetPrivateProfileStringA(const char*, const char*, const char*, char*, DWORD_, const char*);
__declspec(dllimport) DWORD_ WINAPI_ GetPrivateProfileIntA(const char*, const char*, int, const char*);
__declspec(dllimport) int WINAPI_ WritePrivateProfileStringA(const char*, const char*, const char*, const char*);
__declspec(dllimport) char* WINAPI_ CharNextA(const char*);
__declspec(dllimport) DWORD_ WINAPI_ CharLowerBuffA(char*, DWORD_);
__declspec(dllimport) int WINAPI_ UnionRect(RECT_*, const RECT_*, const RECT_*);
__declspec(dllimport) DWORD_ WINAPI_ RegCreateKeyExA(void*, const char*, DWORD_, char*, DWORD_, DWORD_, void*, void**, DWORD_*);
__declspec(dllimport) DWORD_ WINAPI_ RegOpenKeyA(void*, const char*, void**);
__declspec(dllimport) DWORD_ WINAPI_ RegCloseKey(void*);
__declspec(dllimport) DWORD_ WINAPI_ RegSetValueExA(void*, const char*, DWORD_, DWORD_, const void*, DWORD_);
__declspec(dllimport) DWORD_ WINAPI_ RegDeleteValueA(void*, const char*);
__declspec(dllimport) DWORD_ WINAPI_ RegDeleteKeyA(void*, const char*);
__declspec(dllimport) DWORD_ WINAPI_ RegEnumKeyExA(void*, DWORD_, char*, DWORD_*, DWORD_*, char*, DWORD_*, void*);
__declspec(dllimport) DWORD_ WINAPI_ RegEnumValueA(void*, DWORD_, char*, DWORD_*, DWORD_*, DWORD_*, uint8_t*, DWORD_*);
__declspec(dllimport) int32_t WINAPI_ CoInitialize(void*);
__declspec(dllimport) int32_t WINAPI_ CLSIDFromString(const WCHAR_*, void*);
__declspec(dllimport) int32_t WINAPI_ StringFromCLSID(const void*, WCHAR_**);
__declspec(dllimport) void* WINAPI_ CoTaskMemAlloc(DWORD_);
__declspec(dllimport) void* WINAPI_ CoTaskMemRealloc(void*, DWORD_);
__declspec(dllimport) void WINAPI_ CoTaskMemFree(void*);

#define HKCU ((void*)0x80000001)

static char* cat(char* o, const char* s) {
  while (*s) *o++ = *s++;
  *o = 0;
  return o;
}
// Appends v as hex; bytes of a buffer with NULs shown as '|'.
static char* cath(char* o, uint32_t v) {
  static const char d[] = "0123456789abcdef";
  int started = 0;
  for (int i = 28; i >= 0; i -= 4) {
    int n = (v >> i) & 15;
    if (n || started || i == 0) *o++ = d[n], started = 1;
  }
  *o = 0;
  return o;
}
static char* catn(char* o, const char* s, int n) {
  for (int i = 0; i < n; i++) *o++ = s[i] ? s[i] : '|';
  *o = 0;
  return o;
}
// "<ret>:<text>" record of a string-returning call.
static void rec_str(const char* name, uint32_t in, uint32_t ret, const char* b, int n) {
  char out[160], *o = cath(out, ret);
  o = cat(o, ":");
  catn(o, b, n);
  emit_str(name, in, out);
}

// ---------------------------------------------------------- profile files
static void write_file(const char* path, const char* data) {
  void* h = CreateFileA(path, 0x40000000, 0, 0, 2, 0x80, 0);
  DWORD_ n = 0;
  int len = 0;
  while (data[len]) len++;
  WriteFile(h, data, (DWORD_)len, &n, 0);
  CloseHandle(h);
}

static void run_ini(void) {
  static const char kFile[] = "C:\\cmr_api.ini";
  static const char kRaw[] = "C:\\cmr_api_raw.ini";
  char buf[64];
  DeleteFileA(kFile);
  emit("ini_w_new", 0, WritePrivateProfileStringA("Sec", "Key1", "Value 1", kFile), 8);
  WritePrivateProfileStringA("Sec", "k2", "  padded  ", kFile);
  WritePrivateProfileStringA("Sec", "Num", "42", kFile);
  WritePrivateProfileStringA("Sec", "Neg", "-17", kFile);
  WritePrivateProfileStringA("Sec", "Mixed", "12abc", kFile);
  WritePrivateProfileStringA("Other", "a", "1", kFile);
  WritePrivateProfileStringA("Sec", "Key1", "Replaced", kFile);
  WritePrivateProfileStringA("Sec", "Quoted", "\"in quotes\"", kFile);
  DWORD_ n = GetPrivateProfileStringA("Sec", "key1", "dflt", buf, 64, kFile);
  rec_str("ini_get", 0, n, buf, (int)n);
  n = GetPrivateProfileStringA("Sec", "k2", "dflt", buf, 64, kFile);
  rec_str("ini_get_trim", 0, n, buf, (int)n);
  n = GetPrivateProfileStringA("Sec", "Quoted", "dflt", buf, 64, kFile);
  rec_str("ini_get_quoted", 0, n, buf, (int)n);
  n = GetPrivateProfileStringA("Sec", "nokey", "dflt", buf, 64, kFile);
  rec_str("ini_get_defkey", 0, n, buf, (int)n);
  n = GetPrivateProfileStringA("Nosec", "Key1", "dflt", buf, 64, kFile);
  rec_str("ini_get_defsec", 0, n, buf, (int)n);
  n = GetPrivateProfileStringA("Sec", "nokey", 0, buf, 64, kFile);
  rec_str("ini_get_nulldef", 0, n, buf, (int)n);
  n = GetPrivateProfileStringA("Sec", "Key1", "dflt", buf, 5, kFile);
  rec_str("ini_get_trunc", 0, n, buf, 5);
  n = GetPrivateProfileStringA(0, 0, 0, buf, 64, kFile);
  rec_str("ini_get_sections", 0, n, buf, (int)n + 1);
  n = GetPrivateProfileStringA("Sec", 0, 0, buf, 64, kFile);
  rec_str("ini_get_keys", 0, n, buf, (int)n + 1);
  n = GetPrivateProfileStringA("Sec", 0, 0, buf, 8, kFile);
  rec_str("ini_get_keys_trunc", 0, n, buf, 8);
  emit("ini_int_num", 0, GetPrivateProfileIntA("Sec", "Num", 7, kFile), 8);
  emit("ini_int_neg", 0, GetPrivateProfileIntA("Sec", "Neg", 7, kFile), 8);
  emit("ini_int_mixed", 0, GetPrivateProfileIntA("Sec", "Mixed", 7, kFile), 8);
  emit("ini_int_text", 0, GetPrivateProfileIntA("Sec", "Key1", 7, kFile), 8);
  emit("ini_int_def", 0, GetPrivateProfileIntA("Sec", "nokey", 7, kFile), 8);
  emit("ini_w_delkey", 0, WritePrivateProfileStringA("Sec", "Key1", 0, kFile), 8);
  n = GetPrivateProfileStringA("Sec", "Key1", "gone", buf, 64, kFile);
  rec_str("ini_get_deleted", 0, n, buf, (int)n);
  WritePrivateProfileStringA("Other", 0, 0, kFile);
  n = GetPrivateProfileStringA(0, 0, 0, buf, 64, kFile);
  rec_str("ini_sections_after", 0, n, buf, (int)n + 1);
  write_file(kRaw, "; comment\r\n[S2]\r\n x = 5 \r\ny=\"q\"\r\n;z=9\r\nw = a b\r\n");
  n = GetPrivateProfileStringA("S2", 0, 0, buf, 64, kRaw);
  rec_str("ini_raw_keys", 0, n, buf, (int)n + 1);
  n = GetPrivateProfileStringA("s2", "X", "d", buf, 64, kRaw);
  rec_str("ini_raw_x", 0, n, buf, (int)n);
  n = GetPrivateProfileStringA("S2", "w", "d", buf, 64, kRaw);
  rec_str("ini_raw_w", 0, n, buf, (int)n);
  n = GetPrivateProfileStringA("S2", "x", "d", buf, 64, "C:\\cmr_api_none.ini");
  rec_str("ini_nofile", 0, n, buf, (int)n);
  DeleteFileA(kFile);
  DeleteFileA(kRaw);
}

// ------------------------------------------------------------- registry
static const char kKey[] = "Software\\CmrApiTest";

static void reg_clean(void) {
  void* k;
  if (RegOpenKeyA(HKCU, kKey, &k)) return;
  RegCloseKey(k);
  RegDeleteKeyA(HKCU, "Software\\CmrApiTest\\aa");
  RegDeleteKeyA(HKCU, "Software\\CmrApiTest\\bb");
  RegDeleteKeyA(HKCU, "Software\\CmrApiTest\\cc");
  RegDeleteKeyA(HKCU, kKey);
}

static void run_reg(void) {
  void *k = 0, *s;
  char name[32], out[100];
  DWORD_ len, type, dlen, disp;
  uint8_t data[16];
  reg_clean();
  emit("reg_open_missing", 0, RegOpenKeyA(HKCU, kKey, &k), 8);
  emit("reg_create", 0, RegCreateKeyExA(HKCU, kKey, 0, 0, 0, 0xF003F, 0, &k, &disp), 8);
  emit("reg_create_disp", 0, disp, 8);
  const char* subs[] = {"cc", "aa", "bb"};
  for (int i = 0; i < 3; i++) {
    RegCreateKeyExA(k, subs[i], 0, 0, 0, 0xF003F, 0, &s, &disp);
    RegCloseKey(s);
  }
  for (DWORD_ i = 0; i < 5; i++) {
    len = 32;
    DWORD_ r = RegEnumKeyExA(k, i, name, &len, 0, 0, 0, 0);
    char* o = cath(out, r);
    o = cat(o, ":");
    o = r ? o : cath(o, len);
    o = cat(o, ":");
    cat(o, r ? "" : name);
    emit_str("reg_enum_key", i, out);
  }
  len = 2;
  emit("reg_enum_key_small", 0, RegEnumKeyExA(k, 0, name, &len, 0, 0, 0, 0), 8);
  RegSetValueExA(k, "alpha", 0, 1, "one", 4);
  RegSetValueExA(k, "beta", 0, 4, "\x2a\0\0\0", 4);
  RegSetValueExA(k, "gamma", 0, 3, "\1\2\3\4\5", 5);
  for (DWORD_ i = 0; i < 4; i++) {
    len = 32;
    dlen = 16;
    DWORD_ r = RegEnumValueA(k, i, name, &len, 0, &type, data, &dlen);
    char* o = cath(out, r);
    if (!r) {
      o = cat(o, ":");
      o = cat(o, name);
      o = cat(o, ":");
      o = cath(o, len);
      o = cat(o, ",t");
      o = cath(o, type);
      o = cat(o, ",n");
      o = cath(o, dlen);
      o = cat(o, ",d");
      o = cath(o, data[0]);
    }
    emit_str("reg_enum_value", i, out);
  }
  len = 32;
  dlen = 2;
  DWORD_ r = RegEnumValueA(k, 0, name, &len, 0, &type, data, &dlen);
  emit("reg_enum_value_small", 0, r, 8);
  emit("reg_enum_value_small_n", 0, dlen, 8);
  len = 32;
  dlen = 0;
  r = RegEnumValueA(k, 1, name, &len, 0, &type, 0, &dlen);
  emit("reg_enum_value_probe", 0, r, 8);
  emit("reg_enum_value_probe_n", 0, dlen, 8);
  emit("reg_del_value", 0, RegDeleteValueA(k, "beta"), 8);
  emit("reg_del_value_again", 0, RegDeleteValueA(k, "beta"), 8);
  len = 32;
  dlen = 16;
  RegEnumValueA(k, 1, name, &len, 0, &type, data, &dlen);
  emit_str("reg_enum_after_del", 0, name);
  emit("reg_del_key_nonempty", 0, RegDeleteKeyA(HKCU, kKey), 8);
  RegCloseKey(k);
  emit("reg_open_a", 0, RegOpenKeyA(HKCU, kKey, &k), 8);
  RegCloseKey(k);
  reg_clean();
  emit("reg_gone", 0, RegOpenKeyA(HKCU, kKey, &k), 8);
}

// ------------------------------------------------------- small user32 etc.
static void run_small(void) {
  static const WCHAR_ w[] = {'a', 'b', 'c', 0};
  emit("lstrlenw", 0, (uint32_t)lstrlenW(w), 8);
  emit("lstrlenw_null", 0, (uint32_t)lstrlenW(0), 8);
  const char* s = "ab";
  emit("charnext_1", 0, (uint32_t)(CharNextA(s) - s), 8);
  emit("charnext_end", 0, (uint32_t)(CharNextA(s + 2) - (s + 2)), 8);
  char b[16] = "ABC xyZ_09";
  b[7] = (char)0xC0;
  b[8] = (char)0xD7;
  emit("charlowerbuf_n", 0, CharLowerBuffA(b, 9), 8);
  uint64_t h = fnv(b, 10);
  emit("charlowerbuf_hash", 0, h, 16);
  RECT_ a = {1, 2, 10, 20}, c = {5, -3, 12, 8}, e = {7, 7, 7, 9}, d;
  int r = UnionRect(&d, &a, &c);
  emit("unionrect_both", (uint32_t)r, fnv(&d, 16), 16);
  r = UnionRect(&d, &a, &e);
  emit("unionrect_empty_b", (uint32_t)r, fnv(&d, 16), 16);
  r = UnionRect(&d, &e, &c);
  emit("unionrect_empty_a", (uint32_t)r, fnv(&d, 16), 16);
  r = UnionRect(&d, &e, &e);
  emit("unionrect_both_empty", (uint32_t)r, fnv(&d, 16), 16);
}

// IsBadStringPtrA/W on readable strings and an unmapped address, and
// InitializeCriticalSectionEx (resolved dynamically: older systems lack it).
static void run_k32(void) {
  __declspec(dllimport) int WINAPI_ IsBadStringPtrA(const char*, uint32_t);
  __declspec(dllimport) int WINAPI_ IsBadStringPtrW(const WCHAR_*, uint32_t);
  static const WCHAR_ w[] = {'h', 'i', 0};
  emit("isbadstr_a", 0, (uint32_t)IsBadStringPtrA("hello", 100), 8);
  emit("isbadstr_a_short", 0, (uint32_t)IsBadStringPtrA("hello", 2), 8);
  emit("isbadstr_a_zero", 0, (uint32_t)IsBadStringPtrA("hello", 0), 8);
  emit("isbadstr_w", 0, (uint32_t)IsBadStringPtrW(w, 100), 8);
  emit("isbadstr_unmapped", 0,
       (uint32_t)IsBadStringPtrA((const char*)0x10, 4), 8);
  emit("isbadstr_null", 0, (uint32_t)IsBadStringPtrA(0, 4), 8);

  void* k = LoadLibraryA("kernel32.dll");
  // These are stdcall calls: the callee pops the arguments.
  int (WINAPI_ *init)(uint32_t*, uint32_t, uint32_t) =
      (int (WINAPI_ *)(uint32_t*, uint32_t, uint32_t))GetProcAddress(
          k, "InitializeCriticalSectionEx");
  void (WINAPI_ *enter)(uint32_t*) =
      (void (WINAPI_ *)(uint32_t*))GetProcAddress(k, "EnterCriticalSection");
  void (WINAPI_ *leave)(uint32_t*) =
      (void (WINAPI_ *)(uint32_t*))GetProcAddress(k, "LeaveCriticalSection");
  void (WINAPI_ *del)(uint32_t*) =
      (void (WINAPI_ *)(uint32_t*))GetProcAddress(k, "DeleteCriticalSection");
  emit("csex_present", 0, init != 0, 2);
  if (!init) return;
  uint32_t cs[6] = {0, 0, 0, 0, 0, 0};
  emit("csex_ret", 0, (uint32_t)init(cs, 0, 0), 8);
  emit("csex_debuginfo", 0, cs[0] != 0, 2);
  enter(cs);
  enter(cs);
  emit("csex_recursion", 0, cs[2], 8);
  leave(cs);
  leave(cs);
  emit("csex_free", 0, cs[1], 8);
  del(cs);
}

// ------------------------------------------------------------------ ole32
static void run_ole(void) {
  static const WCHAR_ good[] = {'{', '0', '1', '2', '3', '4', '5', '6', '7', '-', 'a', 'B',
                                'c', 'D', '-', '0', '0', '0', '1', '-', '8', '0', '8', '1',
                                '-', '9', 'a', '9', 'b', '9', 'c', '9', 'd', '9', 'e', '9',
                                'f', '}', 0};
  static const WCHAR_ bad[] = {'n', 'o', 't', 'a', 'g', 'u', 'i', 'd', 0};
  static const WCHAR_ shortg[] = {'{', '0', '1', '}', 0};
  uint8_t g[16];
  CoInitialize(0);
  for (int i = 0; i < 16; i++) g[i] = 0xEE;
  emit("clsid_good", 0, (uint32_t)CLSIDFromString(good, g), 8);
  emit("clsid_good_bytes", 0, fnv(g, 16), 16);
  emit("clsid_null", 0, (uint32_t)CLSIDFromString(0, g), 8);
  emit("clsid_null_bytes", 0, fnv(g, 16), 16);
  emit("clsid_bad", 0, (uint32_t)CLSIDFromString(bad, g), 8);
  emit("clsid_short", 0, (uint32_t)CLSIDFromString(shortg, g), 8);
  CLSIDFromString(good, g);
  WCHAR_* str = 0;
  emit("clsid_str", 0, (uint32_t)StringFromCLSID(g, &str), 8);
  char out[48];
  int n = 0;
  for (; str[n]; n++) out[n] = (char)str[n];
  out[n] = 0;
  emit_str("clsid_str_text", (uint32_t)n, out);
  CoTaskMemFree(str);
  uint8_t* p = (uint8_t*)CoTaskMemAlloc(8);
  for (int i = 0; i < 8; i++) p[i] = (uint8_t)(i + 1);
  p = (uint8_t*)CoTaskMemRealloc(p, 4096);
  emit("realloc_grow", 0, fnv(p, 8), 16);
  p = (uint8_t*)CoTaskMemRealloc(p, 3);
  emit("realloc_shrink", 0, fnv(p, 3), 16);
  emit("realloc_zero", 0, CoTaskMemRealloc(p, 0) == 0, 2);
  p = (uint8_t*)CoTaskMemRealloc(0, 16);
  emit("realloc_null", 0, p != 0, 2);
  CoTaskMemFree(p);
}

void run_api_ex(void);  // msvcrt part, grp_api_crt.c

void run_api(void) {
  run_k32();
  run_ini();
  run_reg();
  run_small();
  run_ole();
  run_api_ex();
}
