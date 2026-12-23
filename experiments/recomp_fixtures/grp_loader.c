// Fixture group: modules loaded through COM and device enumeration. Every
// result is a record compared against Wine's. Original code.
#include "rt.h"

__declspec(dllimport) void* WINAPI_ CoLoadLibrary(const uint16_t*, int);
__declspec(dllimport) void* WINAPI_ GetModuleHandleA(const char*);
__declspec(dllimport) DWORD_ WINAPI_ GetLastError(void);
__declspec(dllimport) void WINAPI_ SetLastError(DWORD_);

__declspec(dllimport) unsigned WINAPI_ mixerGetNumDevs(void);

__declspec(dllimport) int WINAPI_ GetKeyboardState(uint8_t*);
__declspec(dllimport) short WINAPI_ GetKeyState(int);

// No key is held during the run: the two queries must agree on every key.
static void keyboard_state(void) {
  uint8_t keys[256];
  for (int i = 0; i < 256; i++) keys[i] = 0x55;
  emit("kbd_state", 0, GetKeyboardState(keys), 1);
  uint32_t agree = 0;
  for (int i = 0; i < 256; i++)
    agree += (keys[i] >> 7) == (GetKeyState(i) < 0) && !(keys[i] & 0x7E);
  emit("kbd_state_agrees", 0, agree, 4);
}

void run_loader(void) {
  keyboard_state();
  // How many mixers there are is the machine's own; the call must answer.
  emit("mixer_count_plausible", 0, mixerGetNumDevs() < 64, 1);
  void* v = CoLoadLibrary((const uint16_t*)L"version.dll", 1);
  emit("co_load", 0, v != 0, 1);
  emit("co_load_same", 0, v == GetModuleHandleA("version.dll"), 1);
  SetLastError(0);
  void* none = CoLoadLibrary((const uint16_t*)L"no_such_module.dll", 1);
  emit("co_load", 1, none != 0, 1);
  emit("co_load_error", 1, GetLastError(), 8);
}
