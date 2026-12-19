// Minimal DLL entry so fixture DLLs link without a CRT.
#include <stdint.h>
int __attribute__((stdcall)) fix_dll_entry(void* h, uint32_t reason, void* r) {
  (void)h; (void)reason; (void)r;
  return 1;
}
