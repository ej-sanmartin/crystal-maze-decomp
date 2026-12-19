// Output helpers (rt.c) for translation units that include Windows headers
// and so cannot include rt.h.
#ifndef SYNTH_EMIT_H_
#define SYNTH_EMIT_H_
#include <stdint.h>
void emit(const char* name, uint64_t in, uint64_t res, int digits);
void emit_str(const char* name, uint64_t in, const char* res);
uint64_t fnv(const void* p, uint32_t n);
int has_arg(const char* token);
#endif
