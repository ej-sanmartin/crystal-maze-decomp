// Freestanding runtime for the regression fixtures (x86 PE32, no CRT).
// Original code. Output lines use the format of lift_fixtures/harness.c:
//   <name> i <input hex> => <result hex>
// so lift_fixtures/compare.py and tools/recomp/difftest.py can read them.
#ifndef RT_H_
#define RT_H_
#include <stdint.h>

#define WINAPI_ __attribute__((stdcall))
#define NOINLINE __attribute__((noinline, used))
typedef unsigned long DWORD_;

__declspec(dllimport) void* WINAPI_ GetStdHandle(DWORD_);
__declspec(dllimport) int WINAPI_ WriteFile(void*, const void*, DWORD_, DWORD_*, void*);
__declspec(dllimport) void WINAPI_ ExitProcess(unsigned);
__declspec(dllimport) void WINAPI_ RaiseException(DWORD_, DWORD_, DWORD_, const uint32_t*);
__declspec(dllimport) void WINAPI_ RtlUnwind(void*, void*, void*, void*);
__declspec(dllimport) const char* WINAPI_ GetCommandLineA(void);
__declspec(dllimport) void* WINAPI_ LoadLibraryA(const char*);
__declspec(dllimport) void* WINAPI_ GetProcAddress(void*, const char*);
__declspec(dllimport) void* WINAPI_ VirtualAlloc(void*, DWORD_, DWORD_, DWORD_);

// Appends "name i <in> => <hex of res>" (digits hex digits) to stdout.
void emit(const char* name, uint64_t in, uint64_t res, int digits);
// Same with a pre-formatted result string.
void emit_str(const char* name, uint64_t in, const char* res);
// Formats the 10 bytes of an x87 extended value plus a 16-bit word.
void fmt80(char* out, const uint8_t* ten, uint16_t extra);
// True if `token` appears in the command line (group selection).
int has_arg(const char* token);
uint32_t lcg(uint32_t* s);
uint64_t fnv(const void* p, uint32_t n);

typedef struct {
  uint8_t b[10];
  uint16_t sw;
} R80;

#endif  // RT_H_
