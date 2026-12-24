// Fixture group: windows of a renderer hosted in a child window. run_focus
// (diffed against Wine) records focus messages, child hit testing and a Blt
// out of a Direct3D render target. run_host_input (native only, fed by the
// runtime's TEST_INPUT) records where host clicks and keys arrive. Original
// code.
#define WIN32_LEAN_AND_MEAN
#define INITGUID
#define COBJMACROS
#define DIRECTDRAW_VERSION 0x0700
#define DIRECT3D_VERSION 0x0700
#include <windows.h>
#include <d3d.h>
#include <ddraw.h>

#include "../recomp_synth/emit.h"

static HWND g_top, g_child;
// Focus messages are recorded only while the fixture itself moves the focus.
static int g_record;

// 1 for the top window, 2 for the child, 0 for none, 9 for another.
static uint32_t Role(HWND h) {
  return !h ? 0 : h == g_top ? 1 : h == g_child ? 2 : 9;
}

static LRESULT CALLBACK FocusProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  // Value: window, gaining (1) or losing (0), the other window.
  if (g_record && (m == WM_SETFOCUS || m == WM_KILLFOCUS))
    emit("focus_msg", 0,
         Role(h) << 8 | (m == WM_SETFOCUS) << 4 | Role((HWND)w), 8);
  return DefWindowProcA(h, m, w, l);
}

// Creates the top window and, at (20, 10) in it, the child.
static void MakeWindows(const char* cls, WNDPROC proc, DWORD ex) {
  WNDCLASSA wc = {0};
  wc.lpfnWndProc = proc;
  wc.lpszClassName = cls;
  RegisterClassA(&wc);
  g_top = CreateWindowExA(ex, cls, "top", WS_POPUP | WS_VISIBLE, 0, 0, 200,
                          150, 0, 0, 0, 0);
  g_child = CreateWindowExA(0, cls, "child", WS_CHILD | WS_VISIBLE, 20, 10,
                            100, 80, g_top, 0, 0, 0);
}

static uint32_t ChildAt(int x, int y) {
  const POINT p = {x, y};
  return Role(ChildWindowFromPoint(g_top, p));
}

// Clears an offscreen render target, copies it to system memory with Blt and
// records a pixel of the copy.
static void BlitTarget(void) {
  IDirectDraw7* dd = 0;
  if (FAILED(DirectDrawCreateEx(0, (void**)&dd, &IID_IDirectDraw7, 0))) return;
  IDirectDraw7_SetCooperativeLevel(dd, g_top, DDSCL_NORMAL);
  DDSURFACEDESC2 d = {0};
  d.dwSize = sizeof d;
  d.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
  d.dwWidth = 64;
  d.dwHeight = 32;
  d.ddpfPixelFormat.dwSize = sizeof d.ddpfPixelFormat;
  d.ddpfPixelFormat.dwFlags = DDPF_RGB;
  d.ddpfPixelFormat.dwRGBBitCount = 32;
  d.ddpfPixelFormat.dwRBitMask = 0xFF0000;
  d.ddpfPixelFormat.dwGBitMask = 0x00FF00;
  d.ddpfPixelFormat.dwBBitMask = 0x0000FF;
  d.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_3DDEVICE;
  IDirectDrawSurface7 *target = 0, *copy = 0;
  IDirectDraw7_CreateSurface(dd, &d, &target, 0);
  d.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
  IDirectDraw7_CreateSurface(dd, &d, &copy, 0);
  IDirect3D7* d3d = 0;
  IDirect3DDevice7* device = 0;
  IDirectDraw7_QueryInterface(dd, &IID_IDirect3D7, (void**)&d3d);
  if (d3d && target)
    IDirect3D7_CreateDevice(d3d, &IID_IDirect3DHALDevice, target, &device);
  emit("focus_rt_device", 0, device != 0 && copy != 0, 1);
  if (device && copy) {
    IDirect3DDevice7_Clear(device, 0, 0, D3DCLEAR_TARGET, 0xFF3366CC, 1, 0);
    IDirectDrawSurface7_Blt(copy, 0, target, 0, DDBLT_WAIT, 0);
    DDSURFACEDESC2 l = {0};
    l.dwSize = sizeof l;
    if (SUCCEEDED(IDirectDrawSurface7_Lock(copy, 0, &l, DDLOCK_WAIT, 0))) {
      emit("focus_rt_pixel", 0, *(uint32_t*)l.lpSurface & 0xFFFFFF, 6);
      IDirectDrawSurface7_Unlock(copy, 0);
    }
  }
  if (device) IDirect3DDevice7_Release(device);
  if (d3d) IDirect3D7_Release(d3d);
  if (copy) IDirectDrawSurface7_Release(copy);
  if (target) IDirectDrawSurface7_Release(target);
  IDirectDraw7_Release(dd);
}

void run_focus(void) {
  MakeWindows("cmr_focus", FocusProc, WS_EX_TOPMOST);
  SetFocus(g_top);
  g_record = 1;
  emit("focus_to_child", 0, Role(SetFocus(g_child)), 1);
  emit("focus_again", 0, Role(SetFocus(g_child)), 1);
  emit("focus_now", 0, Role(GetFocus()), 1);
  emit("focus_to_top", 0, Role(SetFocus(g_top)), 1);
  g_record = 0;
  emit("focus_in_child", 0, ChildAt(30, 20), 1);
  emit("focus_beside_child", 0, ChildAt(150, 100), 1);
  emit("focus_outside", 0, ChildAt(500, 20), 1);
  const POINT in = {30, 20};
  emit("focus_from_point", 0, Role(WindowFromPoint(in)), 1);
  ShowWindow(g_child, SW_HIDE);
  emit("focus_hidden_child", 0, ChildAt(30, 20), 1);
  emit("focus_from_point_hidden", 0, Role(WindowFromPoint(in)), 1);
  BlitTarget();
  // The windows stay: the runtime's graphics device is bound to one.
}

static int g_done;

static LRESULT CALLBACK InputProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_LBUTTONDOWN) {
    emit("host_down_window", 0, Role(h), 1);
    emit("host_down_at", 0, (uint32_t)l, 8);
    SetFocus(h);  // as a control does when clicked
  }
  if (m == WM_KEYDOWN) {
    emit("host_key_window", w, Role(h), 1);
    g_done = 1;
  }
  return DefWindowProcA(h, m, w, l);
}

void run_host_input(void) {
  MakeWindows("cmr_hostinput", InputProc, 0);
  const DWORD start = GetTickCount();
  MSG msg;
  while (!g_done && GetTickCount() - start < 20000) {
    while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
    Sleep(5);
  }
  emit("host_done", 0, g_done, 1);
}
