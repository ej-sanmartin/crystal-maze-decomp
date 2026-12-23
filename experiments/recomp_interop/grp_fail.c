// Start-up failures checked natively by tools/recomp/failcases.py (not Wine
// records): each prints "<token>_before", then fails on purpose so that the
// watchdog or the runtime's diagnostics must explain it. Original code.
#include "../recomp_fixtures/rt.h"

__declspec(dllimport) void* WINAPI_ CreateThread(
    void*, DWORD_, DWORD_(WINAPI_*)(void*), void*, DWORD_, DWORD_*);
__declspec(dllimport) void* WINAPI_ CreateEventA(void*, int, int,
                                                 const char*);
__declspec(dllimport) DWORD_ WINAPI_ WaitForSingleObject(void*, DWORD_);
__declspec(dllimport) void WINAPI_ Sleep(DWORD_);
__declspec(dllimport) void* WINAPI_ CreateWindowExA(
    DWORD_, const char*, const char*, DWORD_, int, int, int, int, void*, void*,
    void*, void*);
__declspec(dllimport) int WINAPI_ PeekMessageA(void*, void*, DWORD_, DWORD_,
                                               DWORD_);
__declspec(dllimport) int WINAPI_ CoInitialize(void*);
__declspec(dllimport) uint16_t WINAPI_ RegisterClassExW(const void*);
__declspec(dllimport) int WINAPI_ CoCreateInstance(const void*, void*, DWORD_,
                                                   const void*, void**);

static DWORD_ WINAPI_ idle_forever(void* unused) {
  (void)unused;
  for (;;) Sleep(50);
  return 0;
}

// Pumps a few window messages, then stops pumping: an unresponsive loop.
static void hang_pump(void) {
  uint8_t msg[48];
  CreateWindowExA(0, "STATIC", "pump", 0x10CF0000, 0, 0, 64, 64, 0, 0, 0, 0);
  for (int i = 0; i < 5; i++) PeekMessageA(msg, 0, 0, 0, 1);
  for (;;) Sleep(50);
}

// The main thread waits on an event nobody sets while another thread runs,
// so this is not a deadlock of every thread.
static void hang_event(void) {
  DWORD_ tid;
  CreateThread(0, 0, idle_forever, 0, 0, &tid);
  WaitForSingleObject(CreateEventA(0, 1, 0, 0), 0xFFFFFFFFu);
}

// Retries a type library that is not registered, forever.
static void hang_typelib(void) {
  static const uint32_t guid[4] = {0x0BADC0DE, 0, 0, 0};
  int(WINAPI_ * load)(const void*, int, int, DWORD_, void**) =
      (int(WINAPI_*)(const void*, int, int, DWORD_, void**))GetProcAddress(
          LoadLibraryA("oleaut32.dll"), "LoadRegTypeLib");
  void* lib = 0;
  while (load(guid, 1, 0, 0, &lib)) Sleep(10);
}

// Creating a class nothing registers must fail with REGDB_E_CLASSNOTREG.
static void fail_com(void) {
  static const uint32_t clsid[4] = {0x0BADC0DE, 0, 0, 0};
  static const uint32_t unknown[4] = {0, 0, 0xC0, 0x46000000};
  void* out = 0;
  CoInitialize(0);
  int hr = CoCreateInstance(clsid, 0, 1, unknown, &out);
  emit("fail_com_hr", 0, (uint32_t)hr, 8);
  ExitProcess(3);
}

// Loads a DLL whose import cannot be resolved, then calls through it.
static void fail_ghost(void) {
  void* m = LoadLibraryA("ighost.dll");
  emit("fail_ghost_loaded", 0, m != 0, 1);
  ((void (*)(void))GetProcAddress(m, "g_call"))();
}

// A window of a class registered by RegisterClassExW: not modelled.
static void fail_wclass(void) {
  static const uint16_t name[] = {'W', 'i', 'd', 'e', 0};
  uint32_t wc[12] = {48};
  wc[10] = (uint32_t)name;
  RegisterClassExW(wc);
  CreateWindowExA(0, "Wide", "w", 0, 0, 0, 8, 8, 0, 0, 0, 0);
}

// Runs the failure named on the command line, if any.
void run_fail(void) {
  static const struct {
    const char* token;
    const char* before;
    void (*run)(void);
  } kCases[] = {
      {" fail_hang_pump", "fail_hang_pump_before", hang_pump},
      {" fail_hang_event", "fail_hang_event_before", hang_event},
      {" fail_hang_typelib", "fail_hang_typelib_before", hang_typelib},
      {" fail_com", "fail_com_before", fail_com},
      {" fail_ghost", "fail_ghost_before", fail_ghost},
      {" fail_wclass", "fail_wclass_before", fail_wclass},
  };
  for (unsigned i = 0; i < sizeof kCases / sizeof kCases[0]; i++) {
    if (!has_arg(kCases[i].token)) continue;
    emit(kCases[i].before, 0, 1, 1);
    kCases[i].run();
  }
}
