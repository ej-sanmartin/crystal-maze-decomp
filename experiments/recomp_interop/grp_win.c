// Window classes and OLE start-up as ATL does them (records diffed against
// Wine): a Unicode class, a window of it, and an ANSI class that
// superclasses it and chains with CallWindowProcA. Original code.
#include "../recomp_fixtures/rt.h"

typedef struct {
  uint32_t size, style;
  void* wndproc;
  int cls_extra, wnd_extra;
  void *instance, *icon, *cursor, *background;
  const void *menu, *name;
  void* small_icon;
} WndClassEx;

typedef struct {
  void *param, *instance, *menu, *parent;
  int cy, cx, y, x;
  uint32_t style;
  const void *name, *cls;
  uint32_t exstyle;
} CreateStruct;

typedef uint32_t(WINAPI_* Proc)(void*, uint32_t, uint32_t, void*);

__declspec(dllimport) int WINAPI_ OleInitialize(void*);
__declspec(dllimport) uint16_t WINAPI_ RegisterClassExW(const void*);
__declspec(dllimport) uint16_t WINAPI_ RegisterClassExA(const void*);
__declspec(dllimport) int WINAPI_ GetClassInfoExA(void*, const char*, void*);
__declspec(dllimport) int WINAPI_ UnregisterClassA(const char*, void*);
__declspec(dllimport) void* WINAPI_ CreateWindowExA(
    DWORD_, const char*, const char*, DWORD_, int, int, int, int, void*, void*,
    void*, void*);
__declspec(dllimport) int WINAPI_ DestroyWindow(void*);
__declspec(dllimport) void* WINAPI_ FindWindowA(const char*, const char*);
__declspec(dllimport) void* WINAPI_ SetWindowLongA(void*, int, void*);
__declspec(dllimport) uint32_t WINAPI_ SendMessageA(void*, uint32_t, uint32_t,
                                                    const void*);
__declspec(dllimport) uint32_t WINAPI_ CallWindowProcA(void*, void*, uint32_t,
                                                       uint32_t, void*);
__declspec(dllimport) uint32_t WINAPI_ DefWindowProcW(void*, uint32_t,
                                                      uint32_t, void*);
__declspec(dllimport) void* WINAPI_ GetModuleHandleA(const char*);
__declspec(dllimport) DWORD_ WINAPI_ GetLastError(void);

enum { kCreate = 1, kSetText = 12, kGetText = 13, kNcCreate = 0x81,
       kChar = 0x102, kApp = 0x8000 };

// What the two procedures saw, one token per message of interest.
static char g_log[256];
static unsigned g_len;

static void add(char c) {
  if (g_len + 1 < sizeof g_log) g_log[g_len++] = c;
  g_log[g_len] = 0;
}
static void add_wide(const uint16_t* s) {
  while (s && *s) add((char)*s++);
}
static void add_narrow(const char* s) {
  while (s && *s) add(*s++);
}
static void add_hex(uint32_t v) {
  for (int i = 12; i >= 0; i -= 4) add("0123456789abcdef"[(v >> i) & 15]);
}

static uint32_t WINAPI_ wide_proc(void* wnd, uint32_t msg, uint32_t wp,
                                  void* lp) {
  if (msg == kNcCreate || msg == kCreate) {
    const CreateStruct* cs = (const CreateStruct*)lp;
    add(msg == kNcCreate ? 'N' : 'C');
    add_wide((const uint16_t*)cs->name);
    add(' ');
  } else if (msg == kSetText) {
    add('S');
    add_wide((const uint16_t*)lp);
    add(' ');
    return 1;
  } else if (msg == kGetText) {
    uint16_t* out = (uint16_t*)lp;
    out[0] = 'w';
    out[1] = 0x20AC;  // the euro sign: byte 0x80 in code page 1252
    out[2] = 0;
    return 2;
  } else if (msg == kChar) {
    add('K');
    add_hex(wp);
    add(' ');
    return 0;
  } else if (msg == kApp) {
    return wp + 1;
  }
  return DefWindowProcW(wnd, msg, wp, lp);
}

static void* g_super;

static uint32_t WINAPI_ narrow_proc(void* wnd, uint32_t msg, uint32_t wp,
                                    void* lp) {
  if (msg == kNcCreate) {
    add('n');
    add_narrow((const char*)((const CreateStruct*)lp)->name);
    add(' ');
  }
  return CallWindowProcA(g_super, wnd, msg, wp, lp);
}

// Sends the same messages to a window and logs the answers.
static void talk(void* wnd) {
  char text[8] = "";
  add_hex(SendMessageA(wnd, kApp, 6, 0));
  add(' ');
  SendMessageA(wnd, kSetText, 0, "hi");
  SendMessageA(wnd, kChar, 0x80, 0);
  add_hex(SendMessageA(wnd, kGetText, sizeof text, text));
  add(' ');
  add_hex((uint8_t)text[0]);
  add_hex((uint8_t)text[1]);
}

// ATL 3.0's window procedure thunk: "mov dword [esp+4], self; jmp proc".
typedef struct __attribute__((packed)) {
  uint32_t mov, self;
  uint8_t jmp;
  uint32_t rel;
} Thunk;

static uint32_t WINAPI_ thunked_proc(void* self, uint32_t msg, uint32_t wp,
                                     void* lp) {
  return *(const uint32_t*)self + wp;  // self arrives in place of the window
}

static void run_thunk(void* wnd) {
  static const uint32_t tag = 0x1000;
  Thunk* t = (Thunk*)VirtualAlloc(0, sizeof *t, 0x3000, 0x40);
  t->mov = 0x042444C7;
  t->self = (uint32_t)&tag;
  t->jmp = 0xE9;
  t->rel = (uint32_t)thunked_proc - (uint32_t)(t + 1);
  emit("win_thunk_call", 0, ((Proc)(void*)t)(0, 0, 5, 0), 8);
  void* old = SetWindowLongA(wnd, -4, t);  // GWL_WNDPROC
  emit("win_thunk_send", 0, SendMessageA(wnd, kApp, 6, 0), 8);
  SetWindowLongA(wnd, -4, old);
}

void run_win(void) {
  static const uint16_t name[] = {'C', 'm', 'r', 'W', 'i', 'd', 'e', 0};
  WndClassEx wc = {48};
  void* self = GetModuleHandleA(0);
  const int first = OleInitialize(0);
  emit("win_ole_first_ok", 0, first == 0 || first == 1, 1);
  emit("win_ole_again", 0, (uint32_t)OleInitialize(0), 8);
  wc.style = 8;  // CS_DBLCLKS
  wc.wndproc = (void*)wide_proc;
  wc.wnd_extra = 8;
  wc.instance = self;
  wc.name = name;
  emit("win_class_w", 0, RegisterClassExW(&wc) != 0, 1);
  emit("win_class_w_again", 0, RegisterClassExW(&wc) == 0, 1);
  emit("win_class_w_error", 0, GetLastError(), 8);

  WndClassEx info = {48};
  static const char ansi[] = "CmrWide";
  emit("win_info_found", 0, GetClassInfoExA(self, ansi, &info) != 0, 1);
  emit("win_info_style", 0, info.style, 8);
  emit("win_info_extra", 0, (uint32_t)info.wnd_extra, 8);
  emit("win_info_proc", 0, info.wndproc != 0, 1);
  emit("win_info_name", 0, info.name == ansi, 1);
  emit("win_info_missing", 0, GetClassInfoExA(self, "NoSuchClass", &info), 8);
  emit("win_info_error", 0, GetLastError(), 8);

  void* wnd = CreateWindowExA(0, ansi, "one", 0, 0, 0, 40, 40, 0, 0, self, 0);
  emit("win_w_created", 0, wnd != 0, 1);
  talk(wnd);
  emit_str("win_w_log", 0, g_log);
  DestroyWindow(wnd);

  g_len = 0;
  GetClassInfoExA(self, ansi, &info);
  g_super = info.wndproc;
  info.wndproc = (void*)narrow_proc;
  info.name = "CmrSuper";
  const uint16_t atom = RegisterClassExA(&info);
  emit("win_super_class", 0, atom != 0, 1);
  // The atom stands for the class name wherever one is accepted.
  const char* by_atom = (const char*)(uint32_t)atom;
  emit("win_info_atom", 0, GetClassInfoExA(self, by_atom, &info) != 0, 1);
  wnd = CreateWindowExA(0, by_atom, "two", 0, 0, 0, 40, 40, 0, 0, self, 0);
  emit("win_super_created", 0, wnd != 0, 1);
  emit("win_find_atom", 0, FindWindowA(by_atom, "two") == wnd, 1);
  talk(wnd);
  emit_str("win_super_log", 0, g_log);
  run_thunk(wnd);
  DestroyWindow(wnd);
  emit("win_unregister", 0,
       UnregisterClassA("CmrSuper", self) && UnregisterClassA(ansi, self), 1);
}
