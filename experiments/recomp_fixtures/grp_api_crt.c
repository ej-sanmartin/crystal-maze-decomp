// Fixture group (part of "api"): msvcrt string, memory and integer
// functions, the startup tables and the x87 control word, resolved with
// GetProcAddress so the freestanding runtime's own memcpy/memset do not
// clash. Compared against Wine's msvcrt. Original code.
#include "rt.h"

typedef int (*cmp_fn)(const char*, const char*);
typedef int (*cmpn_fn)(const char*, const char*, uint32_t);
typedef char* (*str2_fn)(char*, const char*);
typedef char* (*chr_fn)(const char*, int);
typedef char* (*cstr_fn)(const char*, const char*);
typedef char* (*conv_fn)(int, char*, int);
typedef unsigned (*ctl_fn)(unsigned, unsigned);
typedef void (*term_fn)(void);

static void* sym(void* mod, const char* name) { return GetProcAddress(mod, name); }

static int g_term_calls;
static void term_a(void) { g_term_calls += 1; }
static void term_b(void) { g_term_calls += 10; }

static int sgn(int v) { return v < 0 ? -1 : v > 0 ? 1 : 0; }

static uint32_t off(const char* base, const char* p) {
  return p ? (uint32_t)(p - base) : 0xFFFFFFFFu;
}

void run_api_ex(void) {
  void* m = LoadLibraryA("msvcrt.dll");
  emit("crt_loaded", 0, m != 0, 2);
  if (!m) return;
  cmp_fn strcmp_ = (cmp_fn)sym(m, "strcmp");
  cmp_fn stricmp_ = (cmp_fn)sym(m, "_stricmp");
  cmpn_fn strncmp_ = (cmpn_fn)sym(m, "strncmp");
  cmpn_fn strnicmp_ = (cmpn_fn)sym(m, "_strnicmp");
  emit("strcmp_eq", 0, (uint32_t)sgn(strcmp_("abc", "abc")), 8);
  emit("strcmp_lt", 0, (uint32_t)sgn(strcmp_("abc", "abd")), 8);
  emit("strcmp_gt", 0, (uint32_t)sgn(strcmp_("b", "a")), 8);
  emit("strcmp_prefix", 0, (uint32_t)sgn(strcmp_("ab", "abc")), 8);
  emit("strcmp_hibyte", 0, (uint32_t)sgn(strcmp_("\xe9", "a")), 8);
  emit("stricmp_eq", 0, (uint32_t)sgn(stricmp_("HeLLo", "hello")), 8);
  emit("stricmp_lt", 0, (uint32_t)sgn(stricmp_("a", "B")), 8);
  emit("strncmp_eq", 0, (uint32_t)sgn(strncmp_("abcX", "abcY", 3)), 8);
  emit("strncmp_ne", 0, (uint32_t)sgn(strncmp_("abcX", "abcY", 4)), 8);
  emit("strnicmp_eq", 0, (uint32_t)sgn(strnicmp_("ABCx", "abcY", 3)), 8);

  uint32_t (*strlen_)(const char*) = (uint32_t(*)(const char*))sym(m, "strlen");
  emit("strlen", 0, strlen_("hello"), 8);
  emit("strlen_empty", 0, strlen_(""), 8);

  chr_fn strchr_ = (chr_fn)sym(m, "strchr");
  chr_fn strrchr_ = (chr_fn)sym(m, "strrchr");
  cstr_fn strstr_ = (cstr_fn)sym(m, "strstr");
  const char* t = "a/b/c";
  emit("strchr", 0, off(t, strchr_(t, '/')), 8);
  emit("strrchr", 0, off(t, strrchr_(t, '/')), 8);
  emit("strchr_nul", 0, off(t, strchr_(t, 0)), 8);
  emit("strchr_none", 0, off(t, strchr_(t, 'z')), 8);
  emit("strstr", 0, off(t, strstr_(t, "/c")), 8);
  emit("strstr_empty", 0, off(t, strstr_(t, "")), 8);
  emit("strstr_none", 0, off(t, strstr_(t, "xx")), 8);

  char b[32];
  str2_fn strcpy_ = (str2_fn)sym(m, "strcpy");
  str2_fn strcat_ = (str2_fn)sym(m, "strcat");
  strcpy_(b, "abc");
  strcat_(b, "def");
  emit_str("strcpy_cat", 0, b);
  char* (*strncpy_)(char*, const char*, uint32_t) =
      (char*(*)(char*, const char*, uint32_t))sym(m, "strncpy");
  for (int i = 0; i < 16; i++) b[i] = 'x';
  strncpy_(b, "hi", 6);
  emit("strncpy_pad", 0, fnv(b, 8), 16);
  for (int i = 0; i < 16; i++) b[i] = 'x';
  strncpy_(b, "hello", 3);
  emit("strncpy_trunc", 0, fnv(b, 6), 16);
  char* (*lwr)(char*) = (char*(*)(char*))sym(m, "_strlwr");
  char* (*upr)(char*) = (char*(*)(char*))sym(m, "_strupr");
  strcpy_(b, "MiXed_09");
  lwr(b);
  emit_str("strlwr", 0, b);
  upr(b);
  emit_str("strupr", 0, b);

  void* (*memchr_)(const void*, int, uint32_t) = (void*(*)(const void*, int, uint32_t))sym(m, "memchr");
  int (*memcmp_)(const void*, const void*, uint32_t) = (int(*)(const void*, const void*, uint32_t))sym(m, "memcmp");
  void* (*memcpy_)(void*, const void*, uint32_t) = (void*(*)(void*, const void*, uint32_t))sym(m, "memcpy");
  void* (*memmove_)(void*, const void*, uint32_t) = (void*(*)(void*, const void*, uint32_t))sym(m, "memmove");
  void* (*memset_)(void*, int, uint32_t) = (void*(*)(void*, int, uint32_t))sym(m, "memset");
  const char* mem = "abcdef";
  emit("memchr", 0, off(mem, (const char*)memchr_(mem, 'd', 6)), 8);
  emit("memchr_none", 0, off(mem, (const char*)memchr_(mem, 'd', 3)), 8);
  emit("memcmp_lt", 0, (uint32_t)sgn(memcmp_("abc", "abd", 3)), 8);
  emit("memcmp_eq", 0, (uint32_t)sgn(memcmp_("abc", "abd", 2)), 8);
  emit("memcmp_hi", 0, (uint32_t)sgn(memcmp_("\x80", "\x7f", 1)), 8);
  memcpy_(b, "0123456789", 11);
  memmove_(b + 2, b, 6);  // overlapping, forward
  emit_str("memmove_fwd", 0, b);
  memcpy_(b, "0123456789", 11);
  memmove_(b, b + 3, 5);  // overlapping, backward
  emit_str("memmove_back", 0, b);
  memset_(b, 'z', 4);
  emit_str("memset", 0, b);
  emit("memset_ret", 0, memset_(b, 0, 0) == b, 2);

  int (*atoi_)(const char*) = (int(*)(const char*))sym(m, "atoi");
  emit("atoi", 0, (uint32_t)atoi_("  123xyz"), 8);
  emit("atoi_neg", 0, (uint32_t)atoi_("-45"), 8);
  emit("atoi_none", 0, (uint32_t)atoi_("zzz"), 8);
  int (*abs_)(int) = (int(*)(int))sym(m, "abs");
  emit("abs_neg", 0, (uint32_t)abs_(-77), 8);
  conv_fn itoa_ = (conv_fn)sym(m, "_itoa");
  itoa_(-1234, b, 10);
  emit_str("itoa_neg10", 0, b);
  itoa_(-1, b, 16);
  emit_str("itoa_neg16", 0, b);
  itoa_(255, b, 2);
  emit_str("itoa_255_2", 0, b);
  itoa_(0, b, 10);
  emit_str("itoa_zero", 0, b);
  itoa_(35, b, 36);
  emit_str("itoa_36", 0, b);

  term_fn tab[3] = {term_a, 0, term_b};
  void (*initterm)(term_fn*, term_fn*) = (void(*)(term_fn*, term_fn*))sym(m, "_initterm");
  initterm(tab, tab + 3);
  emit("initterm", 0, (uint32_t)g_term_calls, 8);

  int* (*fmode)(void) = (int*(*)(void))sym(m, "__p__fmode");
  int* fm = fmode();
  *fm = 0x4000;
  emit("p_fmode", 0, (uint32_t)*fmode(), 8);

  ctl_fn c87 = (ctl_fn)sym(m, "_control87");
  ctl_fn cfp = (ctl_fn)sym(m, "_controlfp");
  // Earlier groups leave the word as fninit set it (0x37F); start from the
  // Windows default so the record tests the conversion, not that state.
  static const unsigned short kDefaultCw = 0x27F;
  __asm__ volatile("fldcw %0" : : "m"(kDefaultCw));
  unsigned orig = c87(0, 0);
  emit("ctl_initial", 0, orig, 8);
  emit("ctl_pc24", 0, cfp(0x20000, 0x30000), 8);
  emit("ctl_pc53", 0, cfp(0x10000, 0x30000), 8);
  emit("ctl_rc_up", 0, c87(0x200, 0x300), 8);
  emit("ctl_rc_down", 0, c87(0x100, 0x300), 8);
  emit("ctl_mask_zerodiv", 0, c87(0x8, 0x8), 8);
  emit("ctl_mask_inexact", 0, c87(0x1, 0x1), 8);
  emit("ctl_fp_denorm_ignored", 0, cfp(0x80000, 0x80000), 8);
  c87(orig, 0xFFFFF);
  emit("ctl_restored", 0, c87(0, 0) == orig, 2);
}
