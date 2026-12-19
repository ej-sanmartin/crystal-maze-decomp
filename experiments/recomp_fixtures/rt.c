// Output helpers shared by all fixture groups (see rt.h).
#include "rt.h"

static char line[200];
static unsigned len;
static void put(const char* s, unsigned n) {
  DWORD_ w;
  WriteFile(GetStdHandle((DWORD_)-11), s, n, &w, 0);
}
static void str(const char* s) {
  while (*s) line[len++] = *s++;
}
static void hex(uint64_t v, int digits) {
  static const char d[] = "0123456789abcdef";
  for (int i = digits - 1; i >= 0; i--) line[len++] = d[(v >> (4 * i)) & 15];
}
static void head(const char* name, uint64_t in) {
  len = 0;
  str(name);
  str(" i ");
  hex(in, 16);
  str(" => ");
}
static void tail(void) {
  line[len++] = '\n';
  put(line, len);
}
void emit(const char* name, uint64_t in, uint64_t res, int digits) {
  head(name, in);
  hex(res, digits);
  tail();
}
void emit_str(const char* name, uint64_t in, const char* res) {
  head(name, in);
  str(res);
  tail();
}
void fmt80(char* out, const uint8_t* ten, uint16_t extra) {
  static const char d[] = "0123456789abcdef";
  int n = 0;
  for (int i = 9; i >= 0; i--) {
    out[n++] = d[ten[i] >> 4];
    out[n++] = d[ten[i] & 15];
  }
  out[n++] = ' ';
  for (int i = 3; i >= 0; i--) out[n++] = d[(extra >> (4 * i)) & 15];
  out[n] = 0;
}
uint32_t lcg(uint32_t* s) { return *s = *s * 1664525u + 1013904223u; }
uint64_t fnv(const void* p, uint32_t n) {
  const uint8_t* b = (const uint8_t*)p;
  uint64_t h = 1469598103934665603ull;
  for (uint32_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211ull;
  return h;
}
int has_arg(const char* token) {
  const char* cl = GetCommandLineA();
  for (; *cl; cl++) {
    const char *a = cl, *b = token;
    while (*a && *b && *a == *b) a++, b++;
    if (!*b) return 1;
  }
  return 0;
}
