// Fixture group: locale string comparison (CompareStringA, lstrcmpA and
// lstrcmpiA) on ASCII text: the order of every printable character and the
// cases where word sort differs from a byte comparison. Every result is a
// record compared against Wine's. Original code.
#include "rt.h"

__declspec(dllimport) int WINAPI_ CompareStringA(DWORD_, DWORD_, const char*,
                                                 int, const char*, int);
__declspec(dllimport) int WINAPI_ lstrcmpA(const char*, const char*);
__declspec(dllimport) int WINAPI_ lstrcmpiA(const char*, const char*);

#define SYSTEM_LOCALE 0x800

// Sorts the printable characters with `flags` and records the order; a '='
// joins characters that compare equal.
static void order(const char* name, DWORD_ flags) {
  char sorted[96], out[192];
  int n = 0;
  for (int ch = 0x20; ch < 0x7F; ++ch) {
    int i = n++;
    const char c = (char)ch;
    for (; i > 0 && CompareStringA(SYSTEM_LOCALE, flags, &c, 1,
                                   &sorted[i - 1], 1) == 1; --i)
      sorted[i] = sorted[i - 1];
    sorted[i] = c;
  }
  int o = 0;
  for (int i = 0; i < n; ++i) {
    if (i && CompareStringA(SYSTEM_LOCALE, flags, &sorted[i - 1], 1,
                            &sorted[i], 1) == 2)
      out[o++] = '=';
    out[o++] = sorted[i];
  }
  out[o] = 0;
  emit_str(name, flags, out);
}

void run_compare(void) {
  static const char* const pairs[][2] = {
      {"", ""},           {"", "a"},          {"a", "A"},
      {"abc", "abd"},     {"ab", "abc"},      {"aB", "Ab"},
      {"coop", "co-op"},  {"co-op", "coop2"}, {"were", "we're"},
      {"a-b", "a'b"},     {"-a", "a-"},       {"-", ""},
      {"a b", "ab"},      {"a_b", "ab"},      {"10", "9"},
      {"A1", "a2"},       {"a", "B"},         {"http://x", "HTTP"},
      {"Width", "width"}, {"co-op", "Coop"},  {"a-", "A"},
      {"file.a", "file_a"}};
  order("cmp_order", 0);
  order("cmp_order", 1);
  order("cmp_order", 0x1000);
  for (unsigned i = 0; i < sizeof pairs / sizeof pairs[0]; ++i) {
    static const DWORD_ flags[] = {0, 1, 0x1000, 0x1001};
    const char* a = pairs[i][0];
    const char* b = pairs[i][1];
    for (unsigned f = 0; f < 4; ++f) {
      emit("cmp_string", i * 16 + f,
           CompareStringA(SYSTEM_LOCALE, flags[f], a, -1, b, -1), 1);
      emit("cmp_string_swapped", i * 16 + f,
           CompareStringA(SYSTEM_LOCALE, flags[f], b, -1, a, -1), 1);
    }
    emit("cmp_lstr", i, (uint32_t)lstrcmpA(a, b), 8);
    emit("cmp_lstri", i, (uint32_t)lstrcmpiA(a, b), 8);
  }
  emit("cmp_counted", 0, CompareStringA(SYSTEM_LOCALE, 1, "HTTP://", 4,
                                        "http", 4), 1);
  emit("cmp_counted", 1, CompareStringA(SYSTEM_LOCALE, 0, "ab", 1,
                                        "a", -1), 1);
  emit("cmp_null", 0, CompareStringA(SYSTEM_LOCALE, 0, 0, -1, "a", -1), 1);
  emit("cmp_null", 1, (uint32_t)lstrcmpA(0, "a"), 8);
  emit("cmp_null", 2, (uint32_t)lstrcmpiA("a", 0), 8);
  emit("cmp_null", 3, (uint32_t)lstrcmpA(0, 0), 8);
}
