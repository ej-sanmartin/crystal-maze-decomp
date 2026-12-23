// The parts of the 32-bit MSVC 6 std::string ABI the msvcp60 fixtures use:
// the object layout, decorated names and thiscall through function
// pointers. Original code, written from the public decorated names.
#ifndef P60_ABI_H_
#define P60_ABI_H_
#include "../recomp_fixtures/rt.h"

// basic_string<char>: allocator, pointer, length, capacity. The byte before
// the characters is the reference count (copies share the buffer).
typedef struct {
  char pad[4];
  char* ptr;
  uint32_t len, res;
} Str;

#define STR "?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@"
#define OSS "?$basic_ostringstream@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@"

// Functions of msvcp60.dll, looked up by decorated name in load().
typedef struct {
  void *ctor, *copy, *dtor, *assign, *append_ptr, *append_fill, *at, *c_str,
      *compare, *erase, *find, *substr, *plus, *oss_ctor, *oss_int, *oss_str,
      *oss_dtor;
} P60;

// thiscall with the stack arguments args[0..n-1]; the callee pops them.
static uint32_t tc(void* fn, void* self, const uint32_t* args, int n) {
  uint32_t r, d0, d1, d2;
  __asm__ volatile(
      "movl %%esp, %%edi\n"
      "1: decl %%esi\n js 2f\n pushl (%%edx,%%esi,4)\n jmp 1b\n"
      "2: call *%%eax\n movl %%edi, %%esp"
      : "=a"(r), "=c"(d0), "=d"(d1), "=S"(d2)
      : "a"(fn), "c"(self), "d"(args), "S"(n)
      : "edi", "memory", "cc");
  return r;
}

#define TC0(fn, self) tc(fn, self, 0, 0)
#define TC(fn, self, ...)                                        \
  tc(fn, self, (const uint32_t[]){__VA_ARGS__},                  \
     (int)(sizeof((uint32_t[]){__VA_ARGS__}) / sizeof(uint32_t)))

// Fills `p` from msvcp60.dll; returns 1 if every name resolved.
static int load(P60* p) {
  void* m = LoadLibraryA("msvcp60.dll");
  static const char* const kNames[] = {
      "??0" STR "QAE@PBDABV?$allocator@D@1@@Z",
      "??0" STR "QAE@ABV01@@Z",
      "??1" STR "QAE@XZ",
      "?assign@" STR "QAEAAV12@PBDI@Z",
      "?append@" STR "QAEAAV12@PBDI@Z",
      "?append@" STR "QAEAAV12@ID@Z",
      "?at@" STR "QAEAADI@Z",
      "?c_str@" STR "QBEPBDXZ",
      "?compare@" STR "QBEHIIPBDI@Z",
      "?erase@" STR "QAEAAV12@II@Z",
      "?find@" STR "QBEIPBDII@Z",
      "?substr@" STR "QBE?AV12@II@Z",
      "??Hstd@@YA?AV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@0@"
      "ABV10@PBD@Z",
      "??0" OSS "QAE@H@Z",
      "??6?$basic_ostream@DU?$char_traits@D@std@@@std@@QAEAAV01@H@Z",
      "?str@" OSS "QBE?AV?$basic_string@DU?$char_traits@D@std@@"
      "V?$allocator@D@2@@2@XZ",
      "??_D" OSS "QAEXXZ"};
  void** slot = &p->ctor;
  int ok = m != 0;
  for (unsigned i = 0; i < sizeof kNames / sizeof kNames[0]; i++) {
    slot[i] = m ? (void*)GetProcAddress(m, kNames[i]) : 0;
    ok &= slot[i] != 0;
  }
  return ok;
}

static void make(const P60* p, Str* s, const char* text) {
  static char alloc[4];
  TC(p->ctor, s, (uint32_t)text, (uint32_t)alloc);
}

#endif  // P60_ABI_H_
