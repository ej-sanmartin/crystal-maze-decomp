// Synthetic app, "demo" group: an interactive window with a spinning textured
// cube, a mouse-following crosshair and a quiet looping chord. Exercises
// DirectDraw 7 (exclusive-mode primary + back buffer, Flip), Direct3D 7
// (device on the back buffer, transforms, a vertex buffer rewritten every
// frame, a managed texture filled through Lock, pre-transformed 2D
// vertices) and DirectSound (secondary buffer lock/fill/play, mute). All
// geometry, texture and audio are generated here. Original code.
//   Esc quit   Space pause   Left click recolour the texture   M mute
#define WIN32_LEAN_AND_MEAN
#define INITGUID
#define COBJMACROS
#define DIRECT3D_VERSION 0x0700
#define DIRECTDRAW_VERSION 0x0700
#include <windows.h>
#include <ddraw.h>
#include <d3d.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <dsound.h>
#include "emit.h"
#include "synth.h"

#define W 640
#define H 480
#define TEX 64
#define PI 3.14159265f

typedef struct { float x, y, z; DWORD reserved, color, specular; float tu, tv; } LVert;
typedef HRESULT (WINAPI* create8_fn)(const GUID*, IDirectSound8**, IUnknown*);
typedef void (*tone_fn)(int16_t*, uint32_t, double, double);

static int g_quit, g_paused, g_muted, g_click, g_mx = W / 2, g_my = H / 2;

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_KEYDOWN:
      if (w == VK_ESCAPE) g_quit = 1;
      if (w == VK_SPACE) g_paused ^= 1;
      if (w == 'M') g_muted ^= 1;
      return 0;
    case WM_MOUSEMOVE: g_mx = (short)LOWORD(l); g_my = (short)HIWORD(l); return 0;
    case WM_LBUTTONDOWN: g_click++; return 0;
    case WM_CLOSE: g_quit = 1; return 0;
    case WM_DESTROY: g_quit = 1; return 0;
  }
  return DefWindowProcA(h, m, w, l);
}

// x87 sine/cosine: the freestanding build has no libm.
static float sinf_(float x) {
  float r;
  __asm__("fsin" : "=t"(r) : "0"(x));
  return r;
}
static float cosf_(float x) {
  float r;
  __asm__("fcos" : "=t"(r) : "0"(x));
  return r;
}

static void mat_identity(D3DMATRIX* m) {
  for (int i = 0; i < 16; i++) ((float*)m)[i] = (i % 5 == 0) ? 1.0f : 0.0f;
}
static void mat_mul(D3DMATRIX* o, const D3DMATRIX* a, const D3DMATRIX* b) {
  D3DMATRIX r;
  for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++) {
      float s = 0;
      for (int k = 0; k < 4; k++) s += ((const float*)a)[i * 4 + k] * ((const float*)b)[k * 4 + j];
      ((float*)&r)[i * 4 + j] = s;
    }
  *o = r;
}
// Rotation about Y then X (row-vector convention), angles in radians.
static void mat_rot(D3DMATRIX* m, float ay, float ax, float tx, float ty, float tz) {
  const float cy = cosf_(ay), sy = sinf_(ay), cx = cosf_(ax), sx = sinf_(ax);
  D3DMATRIX ry, rx;
  mat_identity(&ry); mat_identity(&rx);
  ry._11 = cy; ry._13 = -sy; ry._31 = sy; ry._33 = cy;
  rx._22 = cx; rx._23 = sx; rx._32 = -sx; rx._33 = cx;
  mat_mul(m, &ry, &rx);
  m->_41 = tx; m->_42 = ty; m->_43 = tz;
}
static void mat_proj(D3DMATRIX* m, float fov, float aspect, float zn, float zf) {
  float t = sinf_(fov / 2) / cosf_(fov / 2);
  mat_identity(m);
  m->_11 = 1.0f / (t * aspect); m->_22 = 1.0f / t;
  m->_33 = zf / (zf - zn); m->_34 = 1.0f; m->_43 = -zn * zf / (zf - zn); m->_44 = 0.0f;
}

static void fill_texture(IDirectDrawSurface7* tex, int phase) {
  DDSURFACEDESC2 sd;
  for (unsigned i = 0; i < sizeof sd; i++) ((char*)&sd)[i] = 0;
  sd.dwSize = sizeof sd;
  if (IDirectDrawSurface7_Lock(tex, 0, &sd, DDLOCK_WAIT | DDLOCK_WRITEONLY, 0) != DD_OK) return;
  static const uint32_t pal[3][2] = {{0xFFE8E8E8, 0xFF2050C0}, {0xFFFFD040, 0xFF402060},
                                     {0xFF60E080, 0xFF204030}};
  for (int y = 0; y < TEX; y++) {
    uint32_t* row = (uint32_t*)((uint8_t*)sd.lpSurface + (uint32_t)y * sd.lPitch);
    for (int x = 0; x < TEX; x++) row[x] = pal[phase % 3][((x / 8) + (y / 8)) & 1];
  }
  IDirectDrawSurface7_Unlock(tex, 0);
}

// 36 vertices of a unit cube, six faces of two triangles, face-shaded.
static void fill_cube(LVert* v, int pulse) {
  static const float f[6][4][3] = {
      {{-1,-1,-1},{-1,1,-1},{1,1,-1},{1,-1,-1}}, {{1,-1,1},{1,1,1},{-1,1,1},{-1,-1,1}},
      {{-1,-1,1},{-1,1,1},{-1,1,-1},{-1,-1,-1}}, {{1,-1,-1},{1,1,-1},{1,1,1},{1,-1,1}},
      {{-1,1,-1},{-1,1,1},{1,1,1},{1,1,-1}},     {{-1,-1,1},{-1,-1,-1},{1,-1,-1},{1,-1,1}}};
  static const float uv[4][2] = {{0, 1}, {0, 0}, {1, 0}, {1, 1}};
  static const int order[6] = {0, 1, 2, 0, 2, 3};
  for (int face = 0; face < 6; face++) {
    int shade = 160 + (face * 19) % 96 + pulse;
    if (shade > 255) shade = 255;
    DWORD col = 0xFF000000u | ((DWORD)shade << 16) | ((DWORD)shade << 8) | (DWORD)shade;
    for (int k = 0; k < 6; k++, v++) {
      int c = order[k];
      v->x = f[face][c][0]; v->y = f[face][c][1]; v->z = f[face][c][2];
      v->reserved = 0; v->color = col; v->specular = 0;
      v->tu = uv[c][0]; v->tv = uv[c][1];
    }
  }
}

static int arg_value(const char* key) {
  const char* cl = GetCommandLineA();
  for (; *cl; cl++) {
    const char *a = cl, *b = key;
    while (*a && *b && *a == *b) a++, b++;
    if (!*b) {
      int n = 0;
      while (*a >= '0' && *a <= '9') n = n * 10 + (*a++ - '0');
      return n;
    }
  }
  return 0;
}

static IDirectSoundBuffer* start_audio(HWND wnd) {
  static int16_t a[22050], b[22050], c[22050];
  void* io = LoadLibraryA("synth_io.dll");
  tone_fn tone = (tone_fn)GetProcAddress(io, "io_gen_tone");
  tone(a, 22050, 220.0, 22050.0);
  tone(b, 22050, 277.0, 22050.0);
  tone(c, 22050, 330.0, 22050.0);
  for (int i = 0; i < 22050; i++) a[i] = (int16_t)((a[i] + b[i] + c[i]) / 3);
  create8_fn create = (create8_fn)GetProcAddress(LoadLibraryA("dsound.dll"), (LPCSTR)11);
  IDirectSound8* ds = 0;
  if (create(0, &ds, 0) != DS_OK) return 0;
  IDirectSound8_SetCooperativeLevel(ds, wnd, DSSCL_PRIORITY);
  WAVEFORMATEX wf = {WAVE_FORMAT_PCM, 1, 22050, 44100, 2, 16, 0};
  DSBUFFERDESC bd = {0};
  bd.dwSize = sizeof bd;
  bd.dwFlags = DSBCAPS_CTRLVOLUME | DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_GLOBALFOCUS;
  bd.dwBufferBytes = sizeof a;
  bd.lpwfxFormat = &wf;
  IDirectSoundBuffer* buf = 0;
  if (IDirectSound8_CreateSoundBuffer(ds, &bd, &buf, 0) != DS_OK) return 0;
  void *p1, *p2;
  DWORD n1, n2;
  HRESULT hr = IDirectSoundBuffer_Lock(buf, 0, sizeof a, &p1, &n1, &p2, &n2, 0);
  emit("demo_audio_lock", 0, (uint32_t)hr, 8);
  for (DWORD i = 0; i < n1; i++) ((uint8_t*)p1)[i] = ((const uint8_t*)a)[i];
  IDirectSoundBuffer_Unlock(buf, p1, n1, p2, n2);
  IDirectSoundBuffer_SetVolume(buf, -1500);
  emit("demo_audio_play", 0, (uint32_t)IDirectSoundBuffer_Play(buf, 0, 0, DSBPLAY_LOOPING), 8);
  return buf;
}

void run_demo(void) {
  const int max_frames = arg_value("frames=");
  WNDCLASSA wc;
  for (unsigned i = 0; i < sizeof wc; i++) ((char*)&wc)[i] = 0;
  wc.lpfnWndProc = WndProc;
  wc.hInstance = GetModuleHandleA(0);
  wc.lpszClassName = "SynthDemo";
  wc.hCursor = LoadCursorA(0, IDC_ARROW);
  RegisterClassA(&wc);
  HWND wnd = CreateWindowExA(0, "SynthDemo", "CMR Native demo (synthetic)", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                             80, 80, W, H, 0, 0, wc.hInstance, 0);
  emit("demo_window", 0, wnd != 0, 2);

  IDirectDraw7* dd = 0;
  emit("demo_ddraw", 0, (uint32_t)DirectDrawCreateEx(0, (void**)&dd, &IID_IDirectDraw7, 0), 8);
  emit("demo_coop", 0, (uint32_t)IDirectDraw7_SetCooperativeLevel(dd, wnd, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_FPUPRESERVE), 8);
  emit("demo_mode", 0, (uint32_t)IDirectDraw7_SetDisplayMode(dd, W, H, 32, 0, 0), 8);
  DDSURFACEDESC2 sd;
  for (unsigned i = 0; i < sizeof sd; i++) ((char*)&sd)[i] = 0;
  sd.dwSize = sizeof sd;
  sd.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
  sd.dwBackBufferCount = 1;
  sd.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_COMPLEX | DDSCAPS_FLIP | DDSCAPS_3DDEVICE;
  IDirectDrawSurface7 *prim = 0, *back = 0;
  emit("demo_primary", 0, (uint32_t)IDirectDraw7_CreateSurface(dd, &sd, &prim, 0), 8);
  DDSCAPS2 caps = {DDSCAPS_BACKBUFFER, 0, 0, 0};
  emit("demo_backbuffer", 0, (uint32_t)IDirectDrawSurface7_GetAttachedSurface(prim, &caps, &back), 8);
  IDirect3D7* d3d = 0;
  IDirectDraw7_QueryInterface(dd, &IID_IDirect3D7, (void**)&d3d);
  IDirect3DDevice7* dev = 0;
  emit("demo_device", 0, (uint32_t)IDirect3D7_CreateDevice(d3d, &IID_IDirect3DHALDevice, back, &dev), 8);
  D3DVIEWPORT7 vp = {0, 0, W, H, 0.0f, 1.0f};
  emit("demo_viewport", 0, (uint32_t)IDirect3DDevice7_SetViewport(dev, &vp), 8);

  for (unsigned i = 0; i < sizeof sd; i++) ((char*)&sd)[i] = 0;
  sd.dwSize = sizeof sd;
  sd.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
  sd.dwWidth = sd.dwHeight = TEX;
  sd.ddsCaps.dwCaps = DDSCAPS_TEXTURE;
  sd.ddsCaps.dwCaps2 = DDSCAPS2_TEXTUREMANAGE;
  sd.ddpfPixelFormat.dwSize = sizeof sd.ddpfPixelFormat;
  sd.ddpfPixelFormat.dwFlags = DDPF_RGB | DDPF_ALPHAPIXELS;
  sd.ddpfPixelFormat.dwRGBBitCount = 32;
  sd.ddpfPixelFormat.dwRBitMask = 0x00FF0000;
  sd.ddpfPixelFormat.dwGBitMask = 0x0000FF00;
  sd.ddpfPixelFormat.dwBBitMask = 0x000000FF;
  sd.ddpfPixelFormat.dwRGBAlphaBitMask = 0xFF000000;
  IDirectDrawSurface7* tex = 0;
  emit("demo_texture", 0, (uint32_t)IDirectDraw7_CreateSurface(dd, &sd, &tex, 0), 8);
  fill_texture(tex, 0);

  D3DVERTEXBUFFERDESC vd = {sizeof vd, D3DVBCAPS_WRITEONLY, D3DFVF_LVERTEX, 36};
  IDirect3DVertexBuffer7* vb = 0;
  emit("demo_vb", 0, (uint32_t)IDirect3D7_CreateVertexBuffer(d3d, &vd, &vb, 0), 8);

  IDirectSoundBuffer* snd = start_audio(wnd);
  D3DMATRIX world, view, proj;
  mat_identity(&view);
  view._43 = 5.0f;
  mat_proj(&proj, PI / 3, (float)W / H, 1.0f, 20.0f);
  IDirect3DDevice7_SetTransform(dev, D3DTRANSFORMSTATE_VIEW, &view);
  IDirect3DDevice7_SetTransform(dev, D3DTRANSFORMSTATE_PROJECTION, &proj);

  float angle = 0;
  int frame = 0, clicks = 0, dirty_clicks = 0;
  DWORD t0 = GetTickCount(), last = t0;
  while (!g_quit && (!max_frames || frame < max_frames)) {
    MSG msg;
    while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) {
      TranslateMessage(&msg);
      DispatchMessageA(&msg);
    }
    if (g_click != clicks) {
      clicks = g_click;
      fill_texture(tex, clicks);
      dirty_clicks++;
    }
    if (snd) {
      DWORD st = 0;
      IDirectSoundBuffer_GetStatus(snd, &st);
      if (g_muted && (st & DSBSTATUS_PLAYING)) IDirectSoundBuffer_Stop(snd);
      if (!g_muted && !(st & DSBSTATUS_PLAYING)) IDirectSoundBuffer_Play(snd, 0, 0, DSBPLAY_LOOPING);
    }
    // Time-based animation, capped near 60 frames per second.
    DWORD now = GetTickCount();
    if (now - last < 16) {
      Sleep(16 - (now - last));
      now = GetTickCount();
    }
    if (!g_paused) angle += 0.0012f * (float)(now - last);
    last = now;
    LVert* v = 0;
    if (IDirect3DVertexBuffer7_Lock(vb, DDLOCK_WAIT | DDLOCK_WRITEONLY | DDLOCK_DISCARDCONTENTS, (void**)&v, 0) == D3D_OK) {
      fill_cube(v, (int)(40.0f * sinf_(angle * 3)));
      IDirect3DVertexBuffer7_Unlock(vb);
    }
    IDirect3DDevice7_Clear(dev, 0, 0, D3DCLEAR_TARGET, 0x00182838, 1.0f, 0);
    IDirect3DDevice7_BeginScene(dev);
    IDirect3DDevice7_SetRenderState(dev, D3DRENDERSTATE_ZENABLE, 0);
    IDirect3DDevice7_SetRenderState(dev, D3DRENDERSTATE_CULLMODE, D3DCULL_CCW);
    IDirect3DDevice7_SetRenderState(dev, D3DRENDERSTATE_LIGHTING, 0);
    IDirect3DDevice7_SetTexture(dev, 0, tex);
    IDirect3DDevice7_SetTextureStageState(dev, 0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    IDirect3DDevice7_SetTextureStageState(dev, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    IDirect3DDevice7_SetTextureStageState(dev, 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    mat_rot(&world, angle, angle * 0.6f, 0, 0, 0);
    IDirect3DDevice7_SetTransform(dev, D3DTRANSFORMSTATE_WORLD, &world);
    IDirect3DDevice7_DrawPrimitiveVB(dev, D3DPT_TRIANGLELIST, vb, 0, 36, 0);
    // The crosshair: pre-transformed vertices, no texture.
    IDirect3DDevice7_SetTexture(dev, 0, 0);
    IDirect3DDevice7_SetTextureStageState(dev, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    IDirect3DDevice7_SetTextureStageState(dev, 0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    SVertex cross[12];
    const float cx = (float)g_mx, cy = (float)g_my;
    static const float off[12][2] = {{-12,-1},{12,-1},{12,1},{-12,-1},{12,1},{-12,1},
                                     {-1,-12},{1,-12},{1,12},{-1,-12},{1,12},{-1,12}};
    for (int i = 0; i < 12; i++) {
      cross[i].x = cx + off[i][0]; cross[i].y = cy + off[i][1]; cross[i].z = 0; cross[i].rhw = 1;
      cross[i].color = 0xFFFFE060; cross[i].specular = 0; cross[i].tu = cross[i].tv = 0;
    }
    IDirect3DDevice7_DrawPrimitive(dev, D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, cross, 12, 0);
    IDirect3DDevice7_EndScene(dev);
    IDirectDrawSurface7_Flip(prim, 0, DDFLIP_WAIT);
    frame++;
  }
  emit("demo_frames", 0, (uint32_t)frame, 8);
  emit("demo_retextured", 0, (uint32_t)dirty_clicks, 8);
  emit("demo_seconds_nonzero", 0, GetTickCount() - t0 > 0, 2);
  if (snd) IDirectSoundBuffer_Stop(snd);
  IDirect3DVertexBuffer7_Release(vb);
  IDirectDrawSurface7_Release(tex);
  IDirect3DDevice7_Release(dev);
  IDirect3D7_Release(d3d);
  IDirectDrawSurface7_Release(prim);
  IDirectDraw7_Release(dd);
  DestroyWindow(wnd);
}
