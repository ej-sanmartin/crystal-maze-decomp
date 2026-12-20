// Synthetic app, diagnostic groups: workloads that fail on purpose so the
// native app's diagnostics can be checked. Original code.
//   unimplemented  calls kernel32!GetSystemPowerStatus, which the HLE does
//                  not provide: a fatal error that names the function.
//   unhandled      reads a null pointer with no SEH handler installed.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "emit.h"

void run_unimplemented(void) {
  SYSTEM_POWER_STATUS s;
  emit("diag_before_call", 0, 1, 2);
  emit("diag_unreachable", 0, GetSystemPowerStatus(&s), 8);
}

void run_unhandled(void) {
  volatile uint32_t* p = (volatile uint32_t*)0x10;
  emit("diag_before_fault", 0, 1, 2);
  emit("diag_unreachable", 0, *p, 8);
}
