// Window-class and OLE start-up as ATL's AtlAxWinInit does it (records
// diffed against Wine). Original code.
#include "../recomp_fixtures/rt.h"

__declspec(dllimport) int WINAPI_ OleInitialize(void*);
__declspec(dllimport) uint16_t WINAPI_ RegisterClassExW(const void*);
__declspec(dllimport) int WINAPI_ UnregisterClassA(const char*, void*);
__declspec(dllimport) void* WINAPI_ GetModuleHandleA(const char*);
__declspec(dllimport) DWORD_ WINAPI_ GetLastError(void);

void run_win(void) {
  static const uint16_t name[] = {'C', 'm', 'r', 'W', 'i', 'd', 'e', 0};
  struct {
    uint32_t size, style;
    void* wndproc;
    int cls_extra, wnd_extra;
    void *instance, *icon, *cursor, *background;
    const uint16_t *menu, *name;
    void* small_icon;
  } wc = {48};
  const int first = OleInitialize(0);
  emit("win_ole_first_ok", 0, first == 0 || first == 1, 1);
  emit("win_ole_again", 0, (uint32_t)OleInitialize(0), 8);
  wc.wndproc = (void*)run_win;  // never called: no window is created
  wc.instance = GetModuleHandleA(0);
  wc.name = name;
  emit("win_class_w", 0, RegisterClassExW(&wc) != 0, 1);
  emit("win_class_w_again", 0, RegisterClassExW(&wc) == 0, 1);
  emit("win_class_w_error", 0, GetLastError(), 8);
  emit("win_class_w_unregister", 0, UnregisterClassA("cmrwide", wc.instance) != 0,
       1);
}
