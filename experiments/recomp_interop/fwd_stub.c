// fwd.dll's only code: a plain export beside the forwarders in fwd.def
// (the lifter needs a .text section) and a DllMain that accepts. Original.
#include "../recomp_fixtures/rt.h"

__attribute__((dllexport, noinline, used)) int32_t fwd_local(int32_t x) {
  return x + 1000;
}
int WINAPI_ mod_entry(void* h, uint32_t reason, void* r) {
  (void)h; (void)reason; (void)r;
  return 1;
}
