// Synthetic app, part of the "gfx" group: IDirectDrawClipper (a clip list
// and a window clipper), the error codes of each, and attaching a clipper
// to a surface with the reference counts that implies. Compared against
// Wine's ddraw. Original code.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#define DIRECTDRAW_VERSION 0x0700
#include <windows.h>
#include <ddraw.h>
#include "emit.h"

// Local copies of the IIDs: the translation unit with INITGUID defines the
// library ones.
static const GUID kClipperIid = {0x6C14DB85, 0xA733, 0x11CE,
                                 {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}};
static const GUID kD3D7Iid = {0xf5049e77, 0x4861, 0x11d2,
                              {0xa4, 0x07, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0xa8}};

typedef struct {
  RGNDATAHEADER hdr;
  RECT rects[2];
} TwoRects;

// Writes "<size>:<hr>" style records for GetClipList results.
static void list_record(const char* name, IDirectDrawClipper* k,
                        const RECT* clip, DWORD bytes) {
  static union {
    RGNDATA data;
    char raw[256];
  } u;
  DWORD size = bytes;
  for (unsigned i = 0; i < sizeof u; i++) u.raw[i] = 0;
  HRESULT hr = IDirectDrawClipper_GetClipList(k, (RECT*)clip, &u.data, &size);
  emit(name, 0, (uint32_t)hr, 8);
  emit(name, 1, size, 8);
  if (hr) return;
  emit(name, 2, u.data.rdh.iType, 8);
  emit(name, 3, u.data.rdh.nCount, 8);
  emit(name, 4, u.data.rdh.nRgnSize, 8);
  emit(name, 5, fnv(&u.data.rdh.rcBound, 16), 16);
  emit(name, 6, fnv(u.data.Buffer, 16 * u.data.rdh.nCount), 16);
}

void run_clipper(IDirectDraw7* dd, IDirectDrawSurface7* surf, HWND wnd) {
  IDirectDrawClipper* k = 0;
  emit("ddc_create_agg", 0,
       (uint32_t)IDirectDraw7_CreateClipper(dd, 0, &k, (IUnknown*)1), 8);
  emit("ddc_create", 0, (uint32_t)IDirectDraw7_CreateClipper(dd, 0, &k, 0), 8);
  void* other = 0;
  emit("ddc_qi_self", 0,
       (uint32_t)IDirectDrawClipper_QueryInterface(k, &kClipperIid, &other), 8);
  if (other) IDirectDrawClipper_Release(k);
  emit("ddc_qi_bad", 0,
       (uint32_t)IDirectDrawClipper_QueryInterface(k, &kD3D7Iid, &other), 8);
  emit("ddc_init", 0, (uint32_t)IDirectDrawClipper_Initialize(k, (LPDIRECTDRAW)dd, 0), 8);
  emit("ddc_init_again", 0, (uint32_t)IDirectDrawClipper_Initialize(k, (LPDIRECTDRAW)dd, 0), 8);

  DWORD size = 0;
  emit("ddc_nolist", 0, (uint32_t)IDirectDrawClipper_GetClipList(k, 0, 0, &size), 8);
  HWND got = (HWND)1;
  emit("ddc_gethwnd_none", 0, (uint32_t)IDirectDrawClipper_GetHWnd(k, &got), 8);
  emit("ddc_gethwnd_none_v", 0, (uint32_t)(uintptr_t)got, 8);
  emit("ddc_sethwnd_flags", 0, (uint32_t)IDirectDrawClipper_SetHWnd(k, 1, wnd), 8);
  emit("ddc_sethwnd", 0, (uint32_t)IDirectDrawClipper_SetHWnd(k, 0, wnd), 8);
  IDirectDrawClipper_GetHWnd(k, &got);
  emit("ddc_gethwnd_v", 0, got == wnd, 2);
  TwoRects tr = {{sizeof(RGNDATAHEADER), RDH_RECTANGLES, 2, 32, {10, 10, 140, 60}},
                 {{10, 10, 50, 50}, {100, 20, 140, 60}}};
  emit("ddc_setlist_hwnd", 0,
       (uint32_t)IDirectDrawClipper_SetClipList(k, (RGNDATA*)&tr, 0), 8);
  emit("ddc_sethwnd_null", 0, (uint32_t)IDirectDrawClipper_SetHWnd(k, 0, 0), 8);
  emit("ddc_setlist_flags_ignored", 0,
       (uint32_t)IDirectDrawClipper_SetClipList(k, (RGNDATA*)&tr, 1), 8);
  emit("ddc_setlist", 0,
       (uint32_t)IDirectDrawClipper_SetClipList(k, (RGNDATA*)&tr, 0), 8);
  emit("ddc_size_query", 0, (uint32_t)IDirectDrawClipper_GetClipList(k, 0, 0, &size), 8);
  emit("ddc_size_query_v", 0, size, 8);
  list_record("ddc_list", k, 0, 256);
  list_record("ddc_list_small", k, 0, 40);
  RECT clip = {20, 20, 120, 40};
  list_record("ddc_list_clipped", k, &clip, 256);
  BOOL changed = 7;
  emit("ddc_changed", 0, (uint32_t)IDirectDrawClipper_IsClipListChanged(k, &changed), 8);
  emit("ddc_changed_v", 0, (uint32_t)changed, 8);
  emit("ddc_setlist_null", 0, (uint32_t)IDirectDrawClipper_SetClipList(k, 0, 0), 8);
  emit("ddc_nolist_after", 0, (uint32_t)IDirectDrawClipper_GetClipList(k, 0, 0, &size), 8);
  IDirectDrawClipper_SetClipList(k, (RGNDATA*)&tr, 0);

  IDirectDrawClipper* back = (IDirectDrawClipper*)1;
  emit("dds_getclipper_none", 0, (uint32_t)IDirectDrawSurface7_GetClipper(surf, &back), 8);
  emit("dds_getclipper_none_v", 0, back == 0, 2);
  emit("dds_setclipper", 0, (uint32_t)IDirectDrawSurface7_SetClipper(surf, k), 8);
  emit("dds_getclipper", 0, (uint32_t)IDirectDrawSurface7_GetClipper(surf, &back), 8);
  emit("dds_getclipper_same", 0, back == k, 2);
  emit("dds_ref_after_get", 0, IDirectDrawClipper_Release(back), 8);
  emit("dds_ref_own", 0, IDirectDrawClipper_Release(k), 8);
  emit("dds_setclipper_null", 0, (uint32_t)IDirectDrawSurface7_SetClipper(surf, 0), 8);
  emit("dds_getclipper_gone", 0, (uint32_t)IDirectDrawSurface7_GetClipper(surf, &back), 8);
}
