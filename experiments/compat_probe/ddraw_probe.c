// Original DirectDraw 7 / Direct3D 7 probe for compatibility diagnosis.
//
// Usage: ddraw_probe.exe [seconds] [d3d] [child] [thread] [fullscreen]   (default 20 s)
//
// Every frame the render target is cleared to a colour that cycles red,
// green, blue once per second. If a layer presents correctly the window
// shows that colour. Modes:
//   (default)   windowed: DDSCL_NORMAL, clipper on the primary, offscreen
//               surface filled and Blt to the primary.
//   d3d         the offscreen surface is a Direct3D 7 render target; the
//               device clears it and draws one white triangle.
//   child       windowed, but all DirectDraw use targets a child window of
//               the top-level window, as the game's render window is.
//   thread      windowed; the window and message pump stay on the main
//               thread, rendering runs on a second thread (the game does
//               this, with DDSCL_MULTITHREADED).
//   fullscreen  the sequence the game uses: DDSCL_EXCLUSIVE|FULLSCREEN,
//               SetDisplayMode 800x600x32, complex flip-chain primary with
//               two back buffers (+3DDEVICE), D3D device on the back buffer,
//               Flip(DONOTWAIT|NOVSYNC) each frame.
// Contains no game code or data.
//
// Build (see docs/COMPATIBILITY.md):
//   zig cc -target x86-windows-gnu ddraw_probe.c -o ddraw_probe.exe \
//       -lddraw -luser32 -lgdi32

#include <initguid.h>
#include <d3d.h>
#include <ddraw.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#define kWidth 320
#define kHeight 200

static const DWORD kColors[] = {0x00FF0000, 0x0000FF00, 0x000000FF};

// Window procedure: quits on close.
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
  if (msg == WM_DESTROY) {
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcA(hwnd, msg, w, l);
}

// Returns a white pre-transformed vertex at screen position (x, y).
static D3DTLVERTEX Vertex(float x, float y) {
  D3DTLVERTEX v = {0};
  v.sx = x;
  v.sy = y;
  v.sz = 0.5f;
  v.rhw = 1.0f;
  v.color = 0xFFFFFFFF;
  return v;
}

// Creates a surface from `d`; returns NULL on failure.
static IDirectDrawSurface7* MakeSurface(IDirectDraw7* dd, DDSURFACEDESC2* d) {
  IDirectDrawSurface7* s = NULL;
  return FAILED(IDirectDraw7_CreateSurface(dd, d, &s, NULL)) ? NULL : s;
}

// Creates a HAL Direct3D 7 device rendering into `target`; NULL on failure.
static IDirect3DDevice7* MakeDevice(IDirectDraw7* dd,
                                    IDirectDrawSurface7* target) {
  IDirect3D7* d3d = NULL;
  IDirect3DDevice7* dev = NULL;
  if (FAILED(IDirectDraw7_QueryInterface(dd, &IID_IDirect3D7, (void**)&d3d)))
    return NULL;
  if (FAILED(IDirect3D7_CreateDevice(d3d, &IID_IDirect3DHALDevice, target,
                                     &dev)))
    return NULL;
  return dev;
}

// Clears the device target to `color` and draws a white triangle.
static void DrawD3d(IDirect3DDevice7* dev, DWORD color) {
  D3DTLVERTEX v[3] = {Vertex(100, 20), Vertex(200, 20), Vertex(150, 120)};
  IDirect3DDevice7_BeginScene(dev);
  IDirect3DDevice7_Clear(dev, 0, NULL, D3DCLEAR_TARGET, color, 1.0f, 0);
  IDirect3DDevice7_SetTexture(dev, 0, NULL);
  IDirect3DDevice7_DrawPrimitive(dev, D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, v,
                                 3, 0);
  IDirect3DDevice7_EndScene(dev);
}

// Fills `s` with `color` using the blitter.
static void FillSurface(IDirectDrawSurface7* s, DWORD color) {
  DDBLTFX fx = {0};
  fx.dwSize = sizeof(fx);
  fx.dwFillColor = color;
  IDirectDrawSurface7_Blt(s, NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT,
                          &fx);
}

// Pumps messages; returns 0 once the window is closed.
static int Pump(void) {
  MSG msg;
  while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
    if (msg.message == WM_QUIT) return 0;
    TranslateMessage(&msg);
    DispatchMessageA(&msg);
  }
  return 1;
}

// Creates the window; `full` makes it a borderless 800x600 popup at (0,0).
static HWND MakeWindow(HINSTANCE inst, int full) {
  WNDCLASSA wc = {0};
  wc.lpfnWndProc = WndProc;
  wc.hInstance = inst;
  wc.lpszClassName = "ddraw_probe";
  wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
  RegisterClassA(&wc);
  if (full)
    return CreateWindowA("ddraw_probe", "ddraw_probe", WS_POPUP | WS_VISIBLE,
                         0, 0, 800, 600, NULL, NULL, inst, NULL);
  RECT r = {0, 0, kWidth, kHeight};
  AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
  return CreateWindowA("ddraw_probe", "ddraw_probe",
                       WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100,
                       r.right - r.left, r.bottom - r.top, NULL, NULL, inst,
                       NULL);
}

// Creates a child window filling the client area of `parent`.
static HWND MakeChild(HINSTANCE inst, HWND parent) {
  return CreateWindowA("ddraw_probe", "child", WS_CHILD | WS_VISIBLE, 0, 0,
                       kWidth, kHeight, parent, NULL, inst, NULL);
}

// Fullscreen flip-chain loop. Returns a non-zero exit code on failure.
static int RunFullscreen(IDirectDraw7* dd, HWND hwnd, int use_d3d,
                         DWORD end) {
  if (FAILED(IDirectDraw7_SetCooperativeLevel(
          dd, hwnd, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN)))
    return 3;
  // Result is informational; the game does not depend on it either.
  IDirectDraw7_SetDisplayMode(dd, 800, 600, 32, 0, 0);
  DDSURFACEDESC2 desc = {0};
  desc.dwSize = sizeof(desc);
  desc.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
  desc.dwBackBufferCount = 2;
  desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_COMPLEX |
                        DDSCAPS_FLIP | DDSCAPS_3DDEVICE;
  IDirectDrawSurface7* primary = MakeSurface(dd, &desc);
  if (!primary) return 4;
  DDSCAPS2 caps = {0};
  caps.dwCaps = DDSCAPS_BACKBUFFER;
  IDirectDrawSurface7* back = NULL;
  if (FAILED(IDirectDrawSurface7_GetAttachedSurface(primary, &caps, &back)))
    return 5;
  IDirect3DDevice7* dev = use_d3d ? MakeDevice(dd, back) : NULL;
  if (use_d3d && !dev) return 7;
  while (Pump() && GetTickCount() < end) {
    DWORD color = kColors[(GetTickCount() / 1000) % 3];
    if (dev)
      DrawD3d(dev, color);
    else
      FillSurface(back, color);
    IDirectDrawSurface7_Flip(primary, NULL, DDFLIP_DONOTWAIT | DDFLIP_NOVSYNC);
    Sleep(16);
  }
  return 0;
}

// State shared with the windowed render loop.
typedef struct {
  HWND hwnd;
  IDirectDrawSurface7* primary;
  IDirectDrawSurface7* back;
  IDirect3DDevice7* dev;
  DWORD end;
  int pump;  // Non-zero: this loop also pumps window messages.
} Windowed;

// Windowed render loop; runs on the main or a worker thread.
static DWORD WINAPI WindowedLoop(LPVOID arg) {
  Windowed* w = (Windowed*)arg;
  while ((!w->pump || Pump()) && GetTickCount() < w->end) {
    DWORD color = kColors[(GetTickCount() / 1000) % 3];
    if (w->dev)
      DrawD3d(w->dev, color);
    else
      FillSurface(w->back, color);
    POINT p = {0, 0};
    ClientToScreen(w->hwnd, &p);
    RECT dst = {p.x, p.y, p.x + kWidth, p.y + kHeight};
    IDirectDrawSurface7_Blt(w->primary, &dst, w->back, NULL, DDBLT_WAIT,
                            NULL);
    Sleep(16);
  }
  return 0;
}

// Windowed Blt setup and loop. Returns a non-zero exit code on failure.
static int RunWindowed(IDirectDraw7* dd, HWND hwnd, int use_d3d, int threaded,
                       DWORD end) {
  DWORD level = DDSCL_NORMAL | (threaded ? DDSCL_MULTITHREADED : 0);
  if (FAILED(IDirectDraw7_SetCooperativeLevel(dd, hwnd, level))) return 3;
  DDSURFACEDESC2 desc = {0};
  desc.dwSize = sizeof(desc);
  desc.dwFlags = DDSD_CAPS;
  desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
  Windowed w = {hwnd, NULL, NULL, NULL, end, !threaded};
  w.primary = MakeSurface(dd, &desc);
  if (!w.primary) return 4;
  IDirectDrawClipper* clipper = NULL;
  IDirectDraw7_CreateClipper(dd, 0, &clipper, NULL);
  IDirectDrawClipper_SetHWnd(clipper, 0, hwnd);
  IDirectDrawSurface7_SetClipper(w.primary, clipper);

  ZeroMemory(&desc, sizeof(desc));
  desc.dwSize = sizeof(desc);
  desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
  desc.ddsCaps.dwCaps =
      DDSCAPS_OFFSCREENPLAIN | (use_d3d ? DDSCAPS_3DDEVICE : 0);
  desc.dwWidth = kWidth;
  desc.dwHeight = kHeight;
  w.back = MakeSurface(dd, &desc);
  if (!w.back) return 5;
  w.dev = use_d3d ? MakeDevice(dd, w.back) : NULL;
  if (use_d3d && !w.dev) return 7;
  if (!threaded) return (int)WindowedLoop(&w);
  HANDLE t = CreateThread(NULL, 0, WindowedLoop, &w, 0, NULL);
  while (Pump() && GetTickCount() < end) Sleep(5);
  WaitForSingleObject(t, 2000);
  return 0;
}

// Entry point; see the usage comment at the top of the file.
int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
  (void)prev;
  (void)show;
  int seconds = cmd && *cmd ? atoi(cmd) : 20;
  int use_d3d = cmd && strstr(cmd, "d3d") != NULL;
  int full = cmd && strstr(cmd, "fullscreen") != NULL;
  HWND hwnd = MakeWindow(inst, full);
  if (cmd && strstr(cmd, "child")) hwnd = MakeChild(inst, hwnd);
  IDirectDraw7* dd = NULL;
  if (FAILED(DirectDrawCreateEx(NULL, (void**)&dd, &IID_IDirectDraw7, NULL)))
    return 2;
  DWORD end = GetTickCount() + seconds * 1000;
  int threaded = cmd && strstr(cmd, "thread") != NULL;
  return full ? RunFullscreen(dd, hwnd, use_d3d, end)
              : RunWindowed(dd, hwnd, use_d3d, threaded, end);
}
