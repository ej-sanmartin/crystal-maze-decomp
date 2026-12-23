// Fixture group: modeless dialogs from templates in this EXE and in a DLL:
// the controls created, WM_INITDIALOG, the dialog procedure's results,
// WM_CLOSE and destruction. Every result is a record compared against
// Wine's. Original code.
#include "rt.h"

typedef void* HWND_;
typedef int (WINAPI_ *DlgProc)(HWND_, unsigned, uint32_t, uint32_t);
typedef struct {
  HWND_ hwnd;
  unsigned message;
  uint32_t wparam, lparam, time;
  int32_t x, y;
} Msg;

__declspec(dllimport) void* WINAPI_ GetModuleHandleA(const char*);
__declspec(dllimport) HWND_ WINAPI_ CreateDialogParamA(void*, const char*,
                                                       HWND_, DlgProc,
                                                       uint32_t);
__declspec(dllimport) HWND_ WINAPI_ GetDlgItem(HWND_, int);
__declspec(dllimport) int32_t WINAPI_ SendDlgItemMessageA(HWND_, int, unsigned,
                                                          uint32_t, uint32_t);
__declspec(dllimport) int WINAPI_ SetDlgItemTextA(HWND_, int, const char*);
__declspec(dllimport) int WINAPI_ GetWindowTextA(HWND_, char*, int);
__declspec(dllimport) int32_t WINAPI_ GetWindowLongA(HWND_, int);
__declspec(dllimport) int32_t WINAPI_ SetWindowLongA(HWND_, int, int32_t);
__declspec(dllimport) int32_t WINAPI_ SendMessageA(HWND_, unsigned, uint32_t,
                                                   uint32_t);
__declspec(dllimport) int WINAPI_ EnableWindow(HWND_, int);
__declspec(dllimport) int32_t WINAPI_ SendMessageTimeoutA(
    HWND_, unsigned, uint32_t, uint32_t, unsigned, unsigned, uint32_t*);
__declspec(dllimport) int WINAPI_ IsWindowEnabled(HWND_);
__declspec(dllimport) int WINAPI_ IsWindowVisible(HWND_);
__declspec(dllimport) int WINAPI_ IsWindow(HWND_);
__declspec(dllimport) HWND_ WINAPI_ GetParent(HWND_);
__declspec(dllimport) HWND_ WINAPI_ SetParent(HWND_, HWND_);
__declspec(dllimport) int WINAPI_ IsChild(HWND_, HWND_);
__declspec(dllimport) int WINAPI_ SetWindowRgn(HWND_, void*, int);
__declspec(dllimport) int WINAPI_ SetPropA(HWND_, const char*, void*);
__declspec(dllimport) void* WINAPI_ GetPropA(HWND_, const char*);
__declspec(dllimport) void* WINAPI_ GetPropW(HWND_, const unsigned short*);
__declspec(dllimport) void* WINAPI_ RemovePropW(HWND_, const unsigned short*);
__declspec(dllimport) int WINAPI_ SetPropW(HWND_, const unsigned short*,
                                           void*);
__declspec(dllimport) void* WINAPI_ RemovePropA(HWND_, const char*);
__declspec(dllimport) int WINAPI_ DestroyWindow(HWND_);
__declspec(dllimport) int WINAPI_ PeekMessageA(Msg*, HWND_, unsigned, unsigned,
                                               unsigned);

static uint32_t g_init_param, g_commands, g_destroyed;

static int WINAPI_ proc(HWND_ h, unsigned msg, uint32_t wp, uint32_t lp) {
  switch (msg) {
    case 0x110:  // WM_INITDIALOG
      g_init_param = lp;
      emit("dlg_init_focus_id", 0,
           wp ? (uint32_t)GetWindowLongA((HWND_)wp, -12) : 0, 8);
      return 1;
    case 0x111: g_commands = g_commands << 8 | (wp & 0xFF); return 1;
    case 0x002: ++g_destroyed; return 0;
    case 0x8001:  // WM_APP + 1: an explicit result
      SetWindowLongA(h, 0, 1234);
      return (int)wp;
  }
  return 0;
}

// Moves the Apply button into the group box and back.
static void reparent(HWND_ h) {
  const HWND_ box = GetDlgItem(h, 226), button = GetDlgItem(h, 1);
  emit("dlg_is_child", 0, IsChild(h, button) != 0, 1);
  emit("dlg_is_child", 1, IsChild(button, h) != 0, 1);
  emit("dlg_is_child", 2, IsChild(h, h) != 0, 1);
  emit("dlg_set_parent", 0, SetParent(button, box) == h, 1);
  emit("dlg_set_parent", 1, GetParent(button) == box, 1);
  emit("dlg_set_parent", 2, GetDlgItem(h, 1) != 0, 1);
  emit("dlg_is_child", 3, IsChild(h, button) != 0, 1);  // grandchild
  emit("dlg_set_parent", 3, SetParent(button, h) == box, 1);
  emit("dlg_set_parent", 4, SetParent((HWND_)0x7777, h) != 0, 1);
}

// Window properties: by name (without case) and by atom, both encodings.
static void properties(HWND_ h) {
  static const unsigned short host[] = {'c', 'm', 'r', 'H', 'O', 'S', 'T', 0};
  emit("dlg_prop", 0, (uint32_t)GetPropA(h, "cmrHost"), 8);
  emit("dlg_prop", 1, SetPropA(h, "CmrHost", (void*)0x1111) != 0, 1);
  emit("dlg_prop", 2, (uint32_t)GetPropW(h, host), 8);
  emit("dlg_prop", 3, SetPropW(h, host, (void*)0x2222) != 0, 1);
  emit("dlg_prop", 4, (uint32_t)GetPropA(h, "cmrhost"), 8);
  emit("dlg_prop", 5, SetPropA(h, (const char*)0x300, (void*)7) != 0, 1);
  emit("dlg_prop", 6, (uint32_t)GetPropW(h, (const unsigned short*)0x300), 8);
  emit("dlg_prop", 7, (uint32_t)RemovePropW(h, host), 8);
  emit("dlg_prop", 8, (uint32_t)RemovePropA(h, "cmrHost"), 8);
  emit("dlg_prop", 9, (uint32_t)GetPropA(h, "cmrHost"), 8);
  emit("dlg_prop", 10, SetPropA((HWND_)0x7777, "x", (void*)1) != 0, 1);
  RemovePropA(h, (const char*)0x300);
  emit("dlg_region", 0, SetWindowRgn(h, 0, 1) != 0, 1);
  emit("dlg_region", 1, SetWindowRgn((HWND_)0x7777, 0, 1) != 0, 1);
}

// Records each control's presence, window type bits and text.
static void controls(HWND_ h) {
  static const int ids[] = {226, 227, 234, -1, 236, 1, 999};
  for (unsigned i = 0; i < sizeof ids / sizeof ids[0]; ++i) {
    char text[32] = "";
    const HWND_ item = GetDlgItem(h, ids[i]);
    emit("dlg_item", i, item != 0, 1);
    if (!item) continue;
    emit("dlg_item_style", i,
         (uint32_t)GetWindowLongA(item, -16) & 0x5001000F, 8);
    emit("dlg_item_parent", i, GetParent(item) == h, 1);
    GetWindowTextA(item, text, sizeof text);
    emit_str("dlg_item_text", i, text);
  }
}

static void exchange(HWND_ h) {
  char text[32] = "";
  emit("dlg_set_text", 0, SetDlgItemTextA(h, 234, "16-bit") != 0, 1);
  emit("dlg_set_text", 1, SetDlgItemTextA(h, 999, "x") != 0, 1);
  GetWindowTextA(GetDlgItem(h, 234), text, sizeof text);
  emit_str("dlg_edit_text", 0, text);
  SendDlgItemMessageA(h, 227, 0xF1, 1, 0);  // BM_SETCHECK
  emit("dlg_check", 0, (uint32_t)SendDlgItemMessageA(h, 227, 0xF0, 0, 0), 8);
  EnableWindow(GetDlgItem(h, 234), 0);
  emit("dlg_enabled", 0, IsWindowEnabled(GetDlgItem(h, 234)) != 0, 1);
  emit("dlg_result", 1, (uint32_t)SendMessageA(h, 0x8001, 1, 0), 8);
  emit("dlg_result", 0, (uint32_t)SendMessageA(h, 0x8001, 0, 0), 8);
  uint32_t result = 99;
  emit("dlg_timeout_ok", 0,
       SendMessageTimeoutA(h, 0x8001, 1, 0, 2, 500, &result) != 0, 1);
  emit("dlg_timeout_result", 0, result, 8);
  emit("dlg_timeout_ok", 1,
       SendMessageTimeoutA(h, 0x0C, 0, (uint32_t)"Renamed", 2, 500,
                           &result) != 0, 1);
  GetWindowTextA(h, text, sizeof text);
  emit_str("dlg_timeout_text", 0, text);
  emit("dlg_timeout_ok", 2,
       SendMessageTimeoutA((HWND_)0x7777, 0x8001, 1, 0, 2, 500, &result) != 0,
       1);
  Msg m;
  g_commands = 0;  // drop the edit control's own change notifications
  SendMessageA(h, 0x10, 0, 0);  // WM_CLOSE posts WM_COMMAND(IDCANCEL)
  emit("dlg_close_direct", 0, g_commands, 8);
  emit("dlg_close_posted", 0, PeekMessageA(&m, h, 0x111, 0x111, 1) != 0, 1);
  emit("dlg_close_wparam", 0, m.wparam, 8);
}

void run_dialog(void) {
  void* self = GetModuleHandleA(0);
  emit("dlg_missing", 0,
       CreateDialogParamA(self, (const char*)999, 0, proc, 0) != 0, 1);
  const HWND_ h = CreateDialogParamA(self, (const char*)101, 0, proc, 0x1234);
  emit("dlg_created", 0, h != 0, 1);
  if (!h) return;
  emit("dlg_init_param", 0, g_init_param, 8);
  emit("dlg_visible", 0, IsWindowVisible(h) != 0, 1);
  char title[32] = "";
  GetWindowTextA(h, title, sizeof title);
  emit_str("dlg_title", 0, title);
  controls(h);
  exchange(h);
  reparent(h);
  properties(h);
  const HWND_ child = GetDlgItem(h, 1);
  DestroyWindow(h);
  emit("dlg_destroyed", 0, g_destroyed, 8);
  emit("dlg_alive", 0, IsWindow(h) != 0, 1);
  emit("dlg_alive", 1, IsWindow(child) != 0, 1);

  void* module = LoadLibraryA("regdll_b.dll");
  const HWND_ ex = CreateDialogParamA(module, (const char*)102, 0, proc, 7);
  emit("dlgex_created", 0, ex != 0, 1);
  if (!ex) return;
  GetWindowTextA(GetDlgItem(ex, 2), title, sizeof title);
  emit_str("dlgex_item_text", 0, title);
  DestroyWindow(ex);
}
