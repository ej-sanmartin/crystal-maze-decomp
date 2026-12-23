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
__declspec(dllimport) void* WINAPI_ GetProcAddress(void*, const char*);
__declspec(dllimport) void* WINAPI_ SetWindowLongW(void*, int, void*);
__declspec(dllimport) uint32_t WINAPI_ CallWindowProcW(void*, void*, uint32_t,
                                                       uint32_t, void*);
__declspec(dllimport) int WINAPI_ GetWindowTextA(void*, char*, int);
__declspec(dllimport) int WINAPI_ GetWindowTextW(void*, uint16_t*, int);
__declspec(dllimport) int WINAPI_ GetWindowTextLengthW(void*);
__declspec(dllimport) DWORD_ WINAPI_ GetLastError(void);
__declspec(dllimport) void* WINAPI_ GetDC(void*);
__declspec(dllimport) void* WINAPI_ GetWindowDC(void*);
__declspec(dllimport) int WINAPI_ ReleaseDC(void*, void*);
__declspec(dllimport) int WINAPI_ ShowWindow(void*, int);

typedef struct { int left, top, right, bottom; } RECT;
__declspec(dllimport) int WINAPI_ GetClipBox(void*, RECT*);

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

static void* g_old;

// A Unicode subclass procedure chaining with `def` or the old procedure.
static uint32_t WINAPI_ sub_proc(void* h, uint32_t m, uint32_t wp, void* lp) {
  if (m == kSetText) {
    add('S');
    add_wide((const uint16_t*)lp);
  }
  if (m == kApp) return DefWindowProcW(h, kSetText, 0, L"via-def");
  return CallWindowProcW(g_old, h, m, wp, lp);
}

// Records the window's text as both encodings read it.
static void rec_text(void* wnd, uint32_t id) {
  char narrow[16] = "";
  uint16_t wide[6] = {0};
  GetWindowTextA(wnd, narrow, sizeof narrow);
  emit_str("win_sub_text", id, narrow);
  emit("win_sub_wlen", id, (uint32_t)GetWindowTextW(wnd, wide, 6), 8);
  g_len = 0;
  g_log[0] = 0;
  add_wide(wide);
  emit_str("win_sub_wtext", id, g_log);
  emit("win_sub_length", id, (uint32_t)GetWindowTextLengthW(wnd), 8);
}

// SetWindowLongW on an ANSI window: text converts both ways, and putting the
// old procedure back leaves it ANSI.
static void run_subclass(void* self) {
  WndClassEx wc = {48};
  wc.wndproc = GetProcAddress(GetModuleHandleA("user32.dll"),
                              "DefWindowProcA");
  wc.instance = self;
  wc.name = "CmrPlain";
  RegisterClassExA(&wc);
  void* wnd = CreateWindowExA(0, "CmrPlain", "old", 0, 0, 0, 40, 40, 0, 0,
                              self, 0);
  void* other = CreateWindowExA(0, "CmrPlain", "other", 0, 0, 0, 40, 40, 0,
                                0, self, 0);
  g_old = SetWindowLongW(wnd, -4, (void*)sub_proc);
  emit("win_sub_old", 0, g_old != 0, 1);
  g_len = 0;
  SendMessageA(wnd, kSetText, 0, "subclassed");
  emit_str("win_sub_log", 0, g_log);
  rec_text(wnd, 0);
  SendMessageA(wnd, kApp, 0, 0);
  rec_text(wnd, 1);
  SetWindowLongW(wnd, -4, g_old);
  g_len = 0;
  g_log[0] = 0;
  SendMessageA(wnd, kSetText, 0, "restored");
  emit_str("win_sub_log", 1, g_log);
  rec_text(wnd, 2);
  SendMessageA(other, kSetText, 0, "untouched");
  rec_text(other, 3);
  DestroyWindow(wnd);
  DestroyWindow(other);
}

// What a DC can draw on, as an engine asks to skip hidden windows.
static void clip_box(void* dc, uint32_t i) {
  RECT box = {-1, -1, -1, -1};
  emit("win_clip_type", i, (uint32_t)GetClipBox(dc, &box), 8);
  emit("win_clip_size", i,
       (uint32_t)(box.right - box.left) << 16 | (uint16_t)(box.bottom - box.top),
       8);
}

static void run_clip_box(void* self) {
  void* wnd = CreateWindowExA(0, "STATIC", "clip", 0x90000000u, 20, 20, 64, 48,
                              0, 0, self, 0);  // WS_POPUP | WS_VISIBLE
  void* dc = GetDC(wnd);
  clip_box(dc, 0);
  ReleaseDC(wnd, dc);
  dc = GetWindowDC(wnd);
  clip_box(dc, 1);
  ShowWindow(wnd, 0);
  clip_box(dc, 2);
  ReleaseDC(wnd, dc);
  DestroyWindow(wnd);
  RECT box;
  emit("win_clip_bad_dc", 0, (uint32_t)GetClipBox((void*)0x1234, &box), 8);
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
  run_subclass(self);
  run_clip_box(self);
  emit("win_unregister", 0,
       UnregisterClassA("CmrSuper", self) && UnregisterClassA(ansi, self), 1);
}
