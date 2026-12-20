// Fixture group "dd1": DirectDraw version 1 (IDirectDraw, IDirectDrawSurface,
// the 108-byte DDSURFACEDESC, 3-argument SetDisplayMode), surfaces in system
// memory, colour keys, clippers bound to a window and QueryInterface between
// versions. Records are diffed against Wine's; nothing depends on desktop
// contents (the primary surface is not read back). Original code.
#define WIN32_LEAN_AND_MEAN
#define INITGUID
#define COBJMACROS
#define DIRECTDRAW_VERSION 0x0700
#include <windows.h>
#include <ddraw.h>
#include "../recomp_synth/emit.h"

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  return DefWindowProcA(h, m, w, l);
}

static void zero(void* p, unsigned n) {
  for (unsigned i = 0; i < n; i++) ((char*)p)[i] = 0;
}
static void pump(void) {
  MSG msg;
  for (int i = 0; i < 4; i++)
    while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
}
static uint32_t U(HRESULT hr) { return (uint32_t)hr; }

static void desc(DDSURFACEDESC* d, DWORD flags, DWORD w, DWORD h, DWORD caps) {
  zero(d, sizeof *d);
  d->dwSize = sizeof *d;
  d->dwFlags = flags;
  d->dwWidth = w;
  d->dwHeight = h;
  d->ddsCaps.dwCaps = caps;
}

// The 24 colour bits of pixel (x, y), as a locked 32-bit surface lays it out.
static uint32_t px(const DDSURFACEDESC* d, int x, int y) {
  return ((const uint32_t*)((const uint8_t*)d->lpSurface + (uint32_t)y * d->lPitch))[x] & 0xFFFFFF;
}

// Hash of w x h pixels from (x0, y0); 0xdead if the surface cannot be locked.
static uint64_t sum(IDirectDrawSurface* s, int x0, int y0, int w, int h) {
  DDSURFACEDESC d;
  zero(&d, sizeof d);
  d.dwSize = sizeof d;
  if (IDirectDrawSurface_Lock(s, 0, &d, DDLOCK_WAIT | DDLOCK_READONLY, 0)) return 0xdead;
  uint64_t acc = 0xcbf29ce484222325ull;
  for (int y = y0; y < y0 + h; y++)
    for (int x = x0; x < x0 + w; x++) acc = (acc ^ px(&d, x, y)) * 0x100000001b3ull;
  IDirectDrawSurface_Unlock(s, 0);
  return acc;
}

static uint32_t count_eq(IDirectDrawSurface* s, int w, int h, uint32_t v) {
  DDSURFACEDESC d;
  zero(&d, sizeof d);
  d.dwSize = sizeof d;
  if (IDirectDrawSurface_Lock(s, 0, &d, DDLOCK_WAIT | DDLOCK_READONLY, 0)) return 0xdead;
  uint32_t n = 0;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) n += px(&d, x, y) == v;
  IDirectDrawSurface_Unlock(s, 0);
  return n;
}

static void fill_pattern(IDirectDrawSurface* s) {
  DDSURFACEDESC d;
  zero(&d, sizeof d);
  d.dwSize = sizeof d;
  emit("dd1_lock", 0, U(IDirectDrawSurface_Lock(s, 0, &d, DDLOCK_WAIT, 0)), 8);
  emit("dd1_lock_desc", 0, d.dwSize | (uint64_t)(d.lPitch >= 256 && !(d.lPitch & 3)) << 32 |
                               (uint64_t)((d.dwFlags & DDSD_LPSURFACE) != 0) << 33, 16);
  for (int y = 0; y < 48; y++)
    for (int x = 0; x < 64; x++)
      ((uint32_t*)((uint8_t*)d.lpSurface + (uint32_t)y * d.lPitch))[x] =
          (uint32_t)(x * 4) << 16 | (uint32_t)(y * 5) << 8 | (uint32_t)((x ^ y) & 0xff);
  DDSURFACEDESC e;
  zero(&e, sizeof e);
  e.dwSize = sizeof e;
  emit("dd1_lock_busy", 0, U(IDirectDrawSurface_Lock(s, 0, &e, DDLOCK_WAIT, 0)), 8);
  emit("dd1_unlock", 0, U(IDirectDrawSurface_Unlock(s, 0)), 8);
  emit("dd1_unlock_again", 0, U(IDirectDrawSurface_Unlock(s, 0)), 8);
}

static void run_surfaces(IDirectDraw* dd) {
  DDSURFACEDESC d;
  IDirectDrawSurface *a = 0, *b = 0, *bad = 0;
  desc(&d, DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT, 64, 48, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY);
  d.dwSize = sizeof(DDSURFACEDESC2);
  emit("dd1_create_size124", 0, U(IDirectDraw_CreateSurface(dd, &d, &bad, 0)), 8);
  d.dwSize = 0;
  emit("dd1_create_size0", 0, U(IDirectDraw_CreateSurface(dd, &d, &bad, 0)), 8);
  desc(&d, DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT, 0, 48, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY);
  emit("dd1_create_zero_width", 0, U(IDirectDraw_CreateSurface(dd, &d, &bad, 0)), 8);
  desc(&d, DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT, 64, 48, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY);
  emit("dd1_create_a", 0, U(IDirectDraw_CreateSurface(dd, &d, &a, 0)), 8);
  emit("dd1_create_b", 0, U(IDirectDraw_CreateSurface(dd, &d, &b, 0)), 8);
  if (!a || !b) return;

  DDSURFACEDESC g;
  zero(&g, sizeof g);
  g.dwSize = sizeof g;
  emit("dd1_getdesc", 0, U(IDirectDrawSurface_GetSurfaceDesc(a, &g)), 8);
  emit("dd1_getdesc_size", 0, g.dwSize | (uint64_t)(g.dwWidth << 16 | g.dwHeight) << 32, 16);
  emit("dd1_getdesc_flags", 0, g.dwFlags & (DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT), 8);
  emit("dd1_getdesc_pf", 0, g.ddpfPixelFormat.dwSize | (uint64_t)g.ddpfPixelFormat.dwFlags << 32, 16);
  emit("dd1_getdesc_caps", 0, g.ddsCaps.dwCaps & ~(DWORD)DDSCAPS_LOCALVIDMEM, 8);
  DDPIXELFORMAT pf;
  zero(&pf, sizeof pf);
  pf.dwSize = sizeof pf;
  emit("dd1_getpf", 0, U(IDirectDrawSurface_GetPixelFormat(a, &pf)), 8);
  emit("dd1_getpf_bits", 0, pf.dwRGBBitCount | (uint64_t)pf.dwRBitMask << 32, 16);
  emit("dd1_getpf_gb", 0, pf.dwGBitMask | (uint64_t)pf.dwBBitMask << 32, 16);

  fill_pattern(a);
  DDSURFACEDESC l;
  zero(&l, sizeof l);
  l.dwSize = sizeof l;
  RECT bad_rect = {0, 0, 100, 10};
  emit("dd1_lock_bad_rect", 0, U(IDirectDrawSurface_Lock(a, &bad_rect, &l, DDLOCK_WAIT, 0)), 8);
  RECT sub = {8, 6, 24, 20};
  emit("dd1_lock_rect", 0, U(IDirectDrawSurface_Lock(a, &sub, &l, DDLOCK_WAIT | DDLOCK_READONLY, 0)), 8);
  emit("dd1_lock_rect_px", 0, px(&l, 0, 0), 8);  // (8, 6) of the surface
  IDirectDrawSurface_Unlock(a, 0);
  emit("dd1_sum_a", 0, sum(a, 0, 0, 64, 48), 16);

  emit("dd1_blt_copy", 0, U(IDirectDrawSurface_Blt(b, 0, a, 0, DDBLT_WAIT, 0)), 8);
  emit("dd1_sum_b", 0, sum(b, 0, 0, 64, 48), 16);
  RECT s1 = {0, 0, 16, 12}, d1 = {32, 24, 64, 48};  // 2x stretch
  emit("dd1_blt_stretch", 0, U(IDirectDrawSurface_Blt(b, &d1, a, &s1, DDBLT_WAIT, 0)), 8);
  emit("dd1_sum_stretch", 0, sum(b, 32, 24, 32, 24), 16);
  DDBLTFX fx;
  zero(&fx, sizeof fx);
  fx.dwSize = sizeof fx;
  fx.dwFillColor = 0x00FF8040;
  RECT f1 = {0, 0, 8, 8};
  emit("dd1_blt_fill", 0, U(IDirectDrawSurface_Blt(b, &f1, 0, 0, DDBLT_COLORFILL | DDBLT_WAIT, &fx)), 8);
  emit("dd1_fill_count", 0, count_eq(b, 64, 48, 0xFF8040), 8);
  fx.dwFillColor = 0x00123456;
  emit("dd1_blt_fill_all", 0, U(IDirectDrawSurface_Blt(b, 0, 0, 0, DDBLT_COLORFILL | DDBLT_WAIT, &fx)), 8);

  DDCOLORKEY ck = {0, 0};  // pixel (0, 0) of the pattern is black
  emit("dd1_setckey", 0, U(IDirectDrawSurface_SetColorKey(a, DDCKEY_SRCBLT, &ck)), 8);
  DDCOLORKEY got = {7, 7};
  emit("dd1_getckey", 0, U(IDirectDrawSurface_GetColorKey(a, DDCKEY_SRCBLT, &got)) |
                             (uint64_t)(got.dwColorSpaceLowValue << 8 | got.dwColorSpaceHighValue) << 32, 16);
  emit("dd1_getckey_dest", 0, U(IDirectDrawSurface_GetColorKey(a, DDCKEY_DESTBLT, &got)), 8);
  emit("dd1_bltfast_key", 0, U(IDirectDrawSurface_BltFast(b, 0, 0, a, 0, DDBLTFAST_SRCCOLORKEY | DDBLTFAST_WAIT)), 8);
  emit("dd1_key_kept", 0, count_eq(b, 64, 48, 0x123456), 8);
  emit("dd1_bltfast", 0, U(IDirectDrawSurface_BltFast(b, 0, 0, a, 0, DDBLTFAST_NOCOLORKEY | DDBLTFAST_WAIT)), 8);
  emit("dd1_key_replaced", 0, count_eq(b, 64, 48, 0x123456), 8);
  emit("dd1_blt_keysrc", 0, U(IDirectDrawSurface_Blt(b, 0, a, 0, DDBLT_KEYSRC | DDBLT_WAIT, 0)), 8);
  emit("dd1_islost", 0, U(IDirectDrawSurface_IsLost(a)), 8);
  emit("dd1_restore", 0, U(IDirectDrawSurface_Restore(a)), 8);

  IDirectDrawSurface* att = (IDirectDrawSurface*)1;
  DDSCAPS caps = {DDSCAPS_BACKBUFFER};
  emit("dd1_attached_none", 0, U(IDirectDrawSurface_GetAttachedSurface(a, &caps, &att)), 8);
  emit("dd1_attached_none_out", 0, att == 0, 1);

  emit("dd1_surf_ref", 0, IDirectDrawSurface_AddRef(a) << 8 | IDirectDrawSurface_Release(a), 8);
  void *s7 = 0, *s1p = 0, *same = 0;
  emit("dd1_surf_qi7", 0, U(IDirectDrawSurface_QueryInterface(a, &IID_IDirectDrawSurface7, &s7)), 8);
  if (s7) {
    emit("dd1_surf_qi7_back", 0, U(IDirectDrawSurface7_QueryInterface((IDirectDrawSurface7*)s7, &IID_IDirectDrawSurface, &s1p)), 8);
    emit("dd1_surf_qi7_same", 0, s1p == (void*)a, 1);
    emit("dd1_surf_qi7_rel", 0, IDirectDrawSurface7_Release((IDirectDrawSurface7*)s7), 8);
    if (s1p) IDirectDrawSurface_Release((IDirectDrawSurface*)s1p);
  }
  emit("dd1_surf_qi_self", 0, U(IDirectDrawSurface_QueryInterface(a, &IID_IDirectDrawSurface, &same)) |
                                  (uint64_t)(same == (void*)a) << 32, 16);
  if (same) IDirectDrawSurface_Release((IDirectDrawSurface*)same);

  emit("dd1_surf_release_b", 0, IDirectDrawSurface_Release(b), 8);
  emit("dd1_surf_release_a", 0, IDirectDrawSurface_Release(a), 8);
}

static void run_primary(IDirectDraw* dd, HWND wnd, DWORD disp_w, DWORD disp_h) {
  DDSURFACEDESC d;
  IDirectDrawSurface *prim = 0, *second = 0, *off = 0;
  desc(&d, DDSD_CAPS, 0, 0, DDSCAPS_PRIMARYSURFACE);
  emit("dd1_primary", 0, U(IDirectDraw_CreateSurface(dd, &d, &prim, 0)), 8);
  if (!prim) return;
  emit("dd1_primary_again", 0, U(IDirectDraw_CreateSurface(dd, &d, &second, 0)), 8);
  DDSURFACEDESC g;
  zero(&g, sizeof g);
  g.dwSize = sizeof g;
  emit("dd1_primary_desc", 0, U(IDirectDrawSurface_GetSurfaceDesc(prim, &g)), 8);
  emit("dd1_primary_caps", 0, ((g.ddsCaps.dwCaps & DDSCAPS_PRIMARYSURFACE) != 0) |
                                  (uint64_t)(g.dwWidth == disp_w && g.dwHeight == disp_h) << 8 |
                                  (uint64_t)((g.dwFlags & DDSD_PIXELFORMAT) != 0) << 16, 8);
  emit("dd1_primary_flip", 0, U(IDirectDrawSurface_Flip(prim, 0, DDFLIP_WAIT)), 8);

  IDirectDrawClipper *clip = 0, *clip2 = 0, *got = 0;
  emit("dd1_clipper_none", 0, U(IDirectDrawSurface_GetClipper(prim, &got)), 8);
  emit("dd1_clipper_create", 0, U(IDirectDraw_CreateClipper(dd, 0, &clip, 0)), 8);
  emit("dd1_clipper_global", 0, U(DirectDrawCreateClipper(0, &clip2, 0)), 8);
  emit("dd1_clipper_sethwnd", 0, U(IDirectDrawClipper_SetHWnd(clip, 0, wnd)), 8);
  HWND hw = 0;
  emit("dd1_clipper_gethwnd", 0, U(IDirectDrawClipper_GetHWnd(clip, &hw)) | (uint64_t)(hw == wnd) << 32, 16);
  emit("dd1_clipper_attach", 0, U(IDirectDrawSurface_SetClipper(prim, clip)), 8);
  got = 0;
  emit("dd1_clipper_get", 0, U(IDirectDrawSurface_GetClipper(prim, &got)) | (uint64_t)(got == clip) << 32, 16);
  if (got) IDirectDrawClipper_Release(got);

  // The window's clip list: its client area, in screen coordinates.
  DWORD need = 0;
  emit("dd1_cliplist_size_hr", 0, U(IDirectDrawClipper_GetClipList(clip, 0, 0, &need)), 8);
  emit("dd1_cliplist_size", 0, need, 8);
  uint8_t buf[256];
  zero(buf, sizeof buf);
  DWORD size = sizeof buf;
  emit("dd1_cliplist_hr", 0, U(IDirectDrawClipper_GetClipList(clip, 0, (RGNDATA*)buf, &size)), 8);
  const RGNDATA* rd = (const RGNDATA*)buf;
  POINT org = {0, 0};
  ClientToScreen(wnd, &org);
  RECT cr;
  GetClientRect(wnd, &cr);
  const RECT* r0 = (const RECT*)rd->Buffer;
  emit("dd1_cliplist_rects", 0, rd->rdh.nCount | (uint64_t)rd->rdh.iType << 32, 16);
  emit("dd1_cliplist_is_client", 0, rd->rdh.nCount == 1 && r0->left == org.x && r0->top == org.y &&
                                         r0->right == org.x + cr.right && r0->bottom == org.y + cr.bottom, 1);

  DDSURFACEDESC o;
  desc(&o, DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT, 64, 48, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY);
  IDirectDraw_CreateSurface(dd, &o, &off, 0);
  DDBLTFX fx;
  zero(&fx, sizeof fx);
  fx.dwSize = sizeof fx;
  fx.dwFillColor = 0x00204060;
  emit("dd1_blt_fill_offscreen", 0, U(IDirectDrawSurface_Blt(off, 0, 0, 0, DDBLT_COLORFILL | DDBLT_WAIT, &fx)), 8);
  RECT dr = {10, 10, 74, 58};
  emit("dd1_blt_to_primary", 0, U(IDirectDrawSurface_Blt(prim, &dr, off, 0, DDBLT_WAIT, 0)), 8);
  emit("dd1_primary_islost", 0, U(IDirectDrawSurface_IsLost(prim)), 8);
  emit("dd1_clipper_detach", 0, U(IDirectDrawSurface_SetClipper(prim, 0)), 8);
  emit("dd1_clipper_release", 0, IDirectDrawClipper_Release(clip), 8);
  IDirectDrawClipper_Release(clip2);
  if (off) IDirectDrawSurface_Release(off);
  emit("dd1_primary_release", 0, IDirectDrawSurface_Release(prim), 8);
}

void run_dd1(void) {
  WNDCLASSA wc;
  zero(&wc, sizeof wc);
  wc.lpfnWndProc = WndProc;
  wc.hInstance = GetModuleHandleA(0);
  wc.lpszClassName = "Dd1Wnd";
  RegisterClassA(&wc);
  HWND wnd = CreateWindowExA(0, "Dd1Wnd", "dd1", WS_OVERLAPPEDWINDOW, 40, 40, 330, 300, 0, 0,
                             wc.hInstance, 0);
  ShowWindow(wnd, SW_SHOWNORMAL);
  pump();

  IDirectDraw* dd = 0;
  emit("dd1_create", 0, U(DirectDrawCreate(0, &dd, 0)), 8);
  if (!dd) return;
  emit("dd1_refs", 0, IDirectDraw_AddRef(dd) << 8 | IDirectDraw_Release(dd), 8);
  void *self = 0, *unk = 0, *d7 = 0, *back = 0, *bogus = (void*)1;
  emit("dd1_qi_self", 0, U(IDirectDraw_QueryInterface(dd, &IID_IDirectDraw, &self)) |
                             (uint64_t)(self == (void*)dd) << 32, 16);
  if (self) IDirectDraw_Release((IDirectDraw*)self);
  emit("dd1_qi_unknown", 0, U(IDirectDraw_QueryInterface(dd, &IID_IUnknown, &unk)), 8);
  if (unk) IDirectDraw_Release((IDirectDraw*)unk);
  emit("dd1_qi_dd7", 0, U(IDirectDraw_QueryInterface(dd, &IID_IDirectDraw7, &d7)), 8);
  if (d7) {
    emit("dd1_qi_dd7_back", 0, U(IDirectDraw7_QueryInterface((IDirectDraw7*)d7, &IID_IDirectDraw, &back)) |
                                   (uint64_t)(back == (void*)dd) << 32, 16);
    if (back) IDirectDraw_Release((IDirectDraw*)back);
    emit("dd1_qi_dd7_release", 0, IDirectDraw7_Release((IDirectDraw7*)d7), 8);
  }
  emit("dd1_qi_bogus", 0, U(IDirectDraw_QueryInterface(dd, &IID_IDirectDrawClipper, &bogus)) |
                              (uint64_t)(bogus == 0) << 32, 16);
  emit("dd1_init_again", 0, U(IDirectDraw_Initialize(dd, 0)), 8);

  DDSURFACEDESC p;
  IDirectDrawSurface* early = 0;
  desc(&p, DDSD_CAPS, 0, 0, DDSCAPS_PRIMARYSURFACE);
  emit("dd1_primary_no_coop", 0, U(IDirectDraw_CreateSurface(dd, &p, &early, 0)), 8);

  emit("dd1_coop_normal", 0, U(IDirectDraw_SetCooperativeLevel(dd, wnd, DDSCL_NORMAL)), 8);
  DDSURFACEDESC m;
  zero(&m, sizeof m);
  m.dwSize = sizeof m;
  emit("dd1_getmode", 0, U(IDirectDraw_GetDisplayMode(dd, &m)), 8);
  emit("dd1_mode_desc", 0, m.dwSize | (uint64_t)(m.dwFlags & (DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT)) << 32, 16);
  emit("dd1_mode_pf", 0, m.ddpfPixelFormat.dwSize | (uint64_t)m.ddpfPixelFormat.dwFlags << 32, 16);
  emit("dd1_mode_masks", 0, m.ddpfPixelFormat.dwRGBBitCount | (uint64_t)m.ddpfPixelFormat.dwRBitMask << 32, 16);
  emit("dd1_setmode_normal", 0, U(IDirectDraw_SetDisplayMode(dd, m.dwWidth, m.dwHeight,
                                                              m.ddpfPixelFormat.dwRGBBitCount)), 8);
  DDCAPS drv, hel;
  zero(&drv, sizeof drv);
  zero(&hel, sizeof hel);
  drv.dwSize = hel.dwSize = sizeof drv;
  emit("dd1_caps", 0, U(IDirectDraw_GetCaps(dd, &drv, &hel)), 8);
  emit("dd1_caps_blt", 0, ((drv.dwCaps & DDCAPS_BLT) != 0) | (uint64_t)((drv.dwCaps & DDCAPS_COLORKEY) != 0) << 8, 8);

  run_surfaces(dd);
  run_primary(dd, wnd, m.dwWidth, m.dwHeight);

  emit("dd1_coop_excl", 0, U(IDirectDraw_SetCooperativeLevel(dd, wnd, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN)), 8);
  emit("dd1_setmode_excl", 0, U(IDirectDraw_SetDisplayMode(dd, m.dwWidth, m.dwHeight,
                                                            m.ddpfPixelFormat.dwRGBBitCount)), 8);
  DDSURFACEDESC n;
  zero(&n, sizeof n);
  n.dwSize = sizeof n;
  IDirectDraw_GetDisplayMode(dd, &n);
  emit("dd1_mode_same", 0, n.dwWidth == m.dwWidth && n.dwHeight == m.dwHeight, 1);
  emit("dd1_restore_mode", 0, U(IDirectDraw_RestoreDisplayMode(dd)), 8);
  emit("dd1_coop_back", 0, U(IDirectDraw_SetCooperativeLevel(dd, wnd, DDSCL_NORMAL)), 8);
  emit("dd1_release", 0, IDirectDraw_Release(dd), 8);
  DestroyWindow(wnd);
  pump();
}
