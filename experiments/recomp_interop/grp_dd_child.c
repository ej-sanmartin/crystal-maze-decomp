// Fixture group: windowed DirectDraw 7 whose cooperative window is a child
// window, as a renderer hosted in another program's window has it. Records
// are diffed against Wine's; the screen is not read back. Original code.
#define WIN32_LEAN_AND_MEAN
#define INITGUID
#define COBJMACROS
#define DIRECTDRAW_VERSION 0x0700
#include <windows.h>
#include <ddraw.h>
#include "../recomp_synth/emit.h"

void run_dd_child(void) {
  WNDCLASSA wc = {0};
  wc.lpfnWndProc = DefWindowProcA;
  wc.lpszClassName = "cmr_dd_child";
  RegisterClassA(&wc);
  const HWND top = CreateWindowExA(0, wc.lpszClassName, "host",
                                   WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0,
                                   320, 240, 0, 0, 0, 0);
  const HWND child = CreateWindowExA(0, wc.lpszClassName, "view",
                                     WS_CHILD | WS_VISIBLE, 0, 0, 320, 240,
                                     top, 0, 0, 0);
  IDirectDraw7* dd = 0;
  emit("ddchild_create", 0,
       (uint32_t)DirectDrawCreateEx(0, (void**)&dd, &IID_IDirectDraw7, 0), 8);
  if (!dd) return;
  emit("ddchild_coop", 0,
       (uint32_t)IDirectDraw7_SetCooperativeLevel(dd, child, DDSCL_NORMAL), 8);
  DDSURFACEDESC2 desc = {0};
  desc.dwSize = sizeof desc;
  desc.dwFlags = DDSD_CAPS;
  desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
  IDirectDrawSurface7* primary = 0;
  emit("ddchild_primary", 0,
       (uint32_t)IDirectDraw7_CreateSurface(dd, &desc, &primary, 0), 8);
  if (primary) IDirectDrawSurface7_Release(primary);
  IDirectDraw7_Release(dd);
  // The window stays: the runtime's graphics device is bound to it.
}
