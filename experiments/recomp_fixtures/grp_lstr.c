// Fixture group: kernel32's ANSI string copy and concatenation, including
// truncation, the zero-size destination and NULL arguments. Every result is
// a record compared against Wine's. Original code.
#include "rt.h"

__declspec(dllimport) char* WINAPI_ lstrcatA(char*, const char*);
__declspec(dllimport) char* WINAPI_ lstrcpynA(char*, const char*, int);

static char g_buf[16];

// Records the buffer and whether the call returned it (1), NULL (0) or
// something else (2).
static void rec(const char* name, const char* rname, uint32_t in,
                const char* ret) {
  emit(rname, in, ret == g_buf ? 1 : ret ? 2 : 0, 1);
  emit_str(name, in, g_buf);
}

static void reset(const char* s) {
  unsigned i = 0;
  for (; i < sizeof g_buf - 1; ++i) g_buf[i] = '#';
  g_buf[i] = 0;
  for (i = 0; *s; ++i) g_buf[i] = *s++;
  g_buf[i] = 0;
}

void run_lstr(void) {
  static const int sizes[] = {-1, 0, 1, 2, 4, 6, 16};
  for (unsigned i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
    reset("old");
    rec("lstr_cpyn", "lstr_cpyn_ret", (uint32_t)sizes[i],
        lstrcpynA(g_buf, "maze", sizes[i]));
  }
  reset("Web");
  rec("lstr_cat", "lstr_cat_ret", 0, lstrcatA(g_buf, "Driver"));
  rec("lstr_cat", "lstr_cat_ret", 1, lstrcatA(g_buf, ""));
  rec("lstr_cat", "lstr_cat_ret", 2, lstrcatA(g_buf, 0));
  rec("lstr_cat", "lstr_cat_ret", 3, lstrcatA(0, "x"));
}
