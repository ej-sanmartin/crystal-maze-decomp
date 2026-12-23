// Fixture group: shlwapi path helpers. Every result is a record compared
// against Wine's. Original code.
#include "rt.h"

__declspec(dllimport) int WINAPI_ PathIsRelativeA(const char*);
__declspec(dllimport) char* WINAPI_ PathCombineA(char*, const char*,
                                                 const char*);

// Folds a string into a record value (position-sensitive).
static uint32_t hash(const char* s) {
  uint32_t h = 2166136261u;
  for (; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u;
  return h;
}

static char g_out[260];

// Marks the output buffer so a call that leaves it alone is visible.
static void mark(void) {
  g_out[0] = '?';
  g_out[1] = 0;
}

void run_shlwapi(void) {
  static const char* const paths[] = {"",       "a",    "a\\b", "\\a", "C:",
                                      "C:\\a",  "c:a",  "\\\\s\\t",    ".",
                                      "..\\a",  "/a",   0};
  for (uint32_t i = 0; i < sizeof paths / sizeof paths[0]; i++)
    emit("path_relative", i, PathIsRelativeA(paths[i]) != 0, 1);

  static const char* const pairs[][2] = {
      {"C:\\game", "data\\a.txt"},   {"C:\\game\\", "a.txt"},
      {"C:\\game", "D:\\x\\y"},      {"C:\\game\\sub", "\\root.txt"},
      {"C:\\game\\sub", "..\\up.txt"}, {"C:\\game", ".\\here.txt"},
      {"C:\\game", ""},              {"C:\\game\\", ""},
      {"", "file.txt"},              {0, "file.txt"},
      {"dir", 0},                    {"C:\\a\\b", ".."},
      {"C:\\a", "..\\..\\.."},       {"C:\\", "a\\.\\b\\..\\c"},
      {"C:", "a"},                   {"rel", "a\\"},
      {"", ""},                      {0, 0}};
  for (uint32_t i = 0; i < sizeof pairs / sizeof pairs[0]; i++) {
    mark();
    char* r = PathCombineA(g_out, pairs[i][0], pairs[i][1]);
    emit("path_combine_ok", i, r == g_out, 1);
    emit("path_combine", i, hash(g_out), 8);
  }
  static char longdir[300];
  for (int i = 0; i < 299; i++) longdir[i] = 'a';
  longdir[299] = 0;
  emit("path_combine_long", 0, PathCombineA(g_out, longdir, "b") != 0, 1);
}
