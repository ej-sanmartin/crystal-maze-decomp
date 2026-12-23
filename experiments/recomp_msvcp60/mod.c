// p60mod.dll: std::string objects created, grown and destroyed in another
// module than the caller's. Original code.
#include "abi.h"

#define EXPORT __declspec(dllexport)

static P60 g_p;

EXPORT int mod_load(void) { return load(&g_p); }

// Constructs `s` from `text` inside this module.
EXPORT void mod_make(Str* s, const char* text) { make(&g_p, s, text); }

// Appends `n` characters `c`, reallocating as needed.
EXPORT void mod_grow(Str* s, uint32_t n, char c) {
  for (uint32_t i = 0; i < n; i++) TC(g_p.append_fill, s, 1, (uint32_t)c);
}

// Destroys a string, wherever it was constructed.
EXPORT void mod_destroy(Str* s) { TC0(g_p.dtor, s); }

int WINAPI_ mod_entry(void* h, uint32_t reason, void* r) {
  (void)h;
  (void)reason;
  (void)r;
  return 1;
}
