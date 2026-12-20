// Fixture group "integ": an original application assembled from the
// middleware of an early-2000s game, run end to end: process and DLL
// initialisation (a chain of lifted DLLs), COM activation and type-library
// discovery (the "com" group, run in between), DirectDraw 1 (windowed primary,
// system-memory back buffer), legacy DirectInput (background mouse), a
// DirectSound looped tone, and a render thread that hands frames to the
// window's thread (PostMessage, event handshake, SendMessage) until a
// graceful shutdown. Records are diffed against Wine's, so the same
// sequence is the native application's integration test. Original code.
#define WIN32_LEAN_AND_MEAN
#define INITGUID
#define DIRECTDRAW_VERSION 0x0300
#define DIRECTINPUT_VERSION 0x0700
#include <windows.h>
#include <mmsystem.h>
#include <ddraw.h>
#include <dinput.h>
#include <dsound.h>
#include "../recomp_synth/emit.h"

__declspec(dllimport) int32_t a_calls_b(int32_t);
__declspec(dllimport) int32_t a_saw_ready(void);

#define FRAMES 90
#define W 256
#define H 192
#define WM_FRAME (WM_APP + 1)
#define WM_DONE (WM_APP + 2)

static HWND g_wnd;
static IDirectDrawSurface *g_prim, *g_back;
static LPDIRECTINPUTDEVICEA g_mouse;
static HANDLE g_presented, g_stop;
static volatile LONG g_presents, g_polls, g_done, g_done_tid, g_timeout, g_blt_bad;
static LONG g_ui_tid;

static uint32_t U(HRESULT hr) { return (uint32_t)hr; }
static void zero(void* p, unsigned n) {
  for (unsigned i = 0; i < n; i++) ((char*)p)[i] = 0;
}

// Presents the back buffer on the window's client area and polls the mouse.
static void present(void) {
  POINT o = {0, 0};
  ClientToScreen(g_wnd, &o);
  RECT dr = {o.x, o.y, o.x + W, o.y + H};
  if (FAILED(IDirectDrawSurface_Blt(g_prim, &dr, g_back, 0, DDBLT_WAIT, 0))) g_blt_bad++;
  else g_presents++;
  uint8_t st[16];
  if (g_mouse && IDirectInputDevice_GetDeviceState(g_mouse, 16, st) == DI_OK) g_polls++;
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_FRAME:
      present();
      SetEvent(g_presented);
      return 0;
    case WM_DONE:
      g_done_tid = (LONG)GetCurrentThreadId();
      g_done = 1;
      PostQuitMessage(0);
      return 7;
    case WM_TIMER:
      g_timeout = 1;
      PostQuitMessage(1);
      return 0;
  }
  return DefWindowProcA(h, m, w, l);
}

// Fills frame f into the back buffer (a moving gradient).
static int draw(int f) {
  DDSURFACEDESC d;
  zero(&d, sizeof d);
  d.dwSize = sizeof d;
  if (FAILED(IDirectDrawSurface_Lock(g_back, 0, &d, DDLOCK_WAIT, 0))) return 0;
  for (int y = 0; y < H; y++) {
    uint32_t* row = (uint32_t*)((uint8_t*)d.lpSurface + (uint32_t)y * (uint32_t)d.lPitch);
    for (int x = 0; x < W; x++)
      row[x] = (uint32_t)((x + f * 4) & 255) << 16 | (uint32_t)((y * 2) & 255) << 8 |
               (uint32_t)((f * 4) & 255);
  }
  IDirectDrawSurface_Unlock(g_back, d.lpSurface);
  return 1;
}

// The render thread: draws a frame, hands it to the window's thread and
// waits until it is on screen; reports completion with SendMessage.
static DWORD WINAPI render_thread(void* arg) {
  (void)arg;
  HANDLE both[2] = {g_presented, g_stop};
  for (int f = 0; f < FRAMES; f++) {
    if (!draw(f)) return 1;
    PostMessageA(g_wnd, WM_FRAME, (WPARAM)f, 0);
    if (WaitForMultipleObjects(2, both, FALSE, 10000) != WAIT_OBJECT_0) return 2;
    Sleep(8);
  }
  return SendMessageA(g_wnd, WM_DONE, 0, 0) == 7 ? 0 : 3;
}

static uint64_t back_hash(void) {
  DDSURFACEDESC d;
  zero(&d, sizeof d);
  d.dwSize = sizeof d;
  if (FAILED(IDirectDrawSurface_Lock(g_back, 0, &d, DDLOCK_WAIT, 0))) return 0;
  uint64_t h = 14695981039346656037ull;
  for (int y = 0; y < H; y++) {
    const uint8_t* row = (const uint8_t*)d.lpSurface + (uint32_t)y * (uint32_t)d.lPitch;
    for (int i = 0; i < W * 4; i++) h = (h ^ row[i]) * 1099511628211ull;
  }
  IDirectDrawSurface_Unlock(g_back, d.lpSurface);
  return h;
}

typedef HRESULT(WINAPI* ds_create_fn)(const GUID*, LPDIRECTSOUND*, IUnknown*);

// A one-second looped tone; returns the buffer (0 if sound is unavailable).
static IDirectSoundBuffer* start_audio(LPDIRECTSOUND* ds_out) {
  HMODULE dll = LoadLibraryA("dsound.dll");
  ds_create_fn create = dll ? (ds_create_fn)GetProcAddress(dll, (LPCSTR)1) : 0;
  LPDIRECTSOUND ds = 0;
  HRESULT hr = create ? create(0, &ds, 0) : (HRESULT)0x80004005;
  emit("integ_audio_create", 0, U(hr), 8);
  if (FAILED(hr)) return 0;
  emit("integ_audio_coop", 0, U(IDirectSound_SetCooperativeLevel(ds, g_wnd, DSSCL_PRIORITY)), 8);
  static int16_t tone[22050];
  for (int i = 0; i < 22050; i++) tone[i] = ((i / 25) & 1) ? 6000 : -6000;  // ~440 Hz square
  WAVEFORMATEX wf = {WAVE_FORMAT_PCM, 1, 22050, 44100, 2, 16, 0};
  DSBUFFERDESC bd;
  zero(&bd, sizeof bd);
  bd.dwSize = sizeof bd;
  bd.dwFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_GLOBALFOCUS;
  bd.dwBufferBytes = sizeof tone;
  bd.lpwfxFormat = &wf;
  IDirectSoundBuffer* buf = 0;
  emit("integ_audio_buffer", 0, U(IDirectSound_CreateSoundBuffer(ds, &bd, &buf, 0)), 8);
  if (!buf) return 0;
  void *p1, *p2;
  DWORD n1, n2;
  if (SUCCEEDED(IDirectSoundBuffer_Lock(buf, 0, sizeof tone, &p1, &n1, &p2, &n2, 0))) {
    for (DWORD i = 0; i < n1; i++) ((uint8_t*)p1)[i] = ((const uint8_t*)tone)[i];
    IDirectSoundBuffer_Unlock(buf, p1, n1, p2, n2);
  }
  emit("integ_audio_play", 0, U(IDirectSoundBuffer_Play(buf, 0, 0, DSBPLAY_LOOPING)), 8);
  *ds_out = ds;
  return buf;
}

// Steps 1 and 2 of the sequence are the DLL chain here and the "com"
// group (imp_main.c runs it between this and run_integ).
void run_integ_init(void) {
  emit("integ_dll_chain", 0, (uint32_t)a_calls_b(3), 8);
  emit("integ_dll_init_order", 0, (uint32_t)a_saw_ready(), 8);
}

void run_integ(void) {
  // 3. Window, DirectDraw 1, legacy DirectInput.
  HINSTANCE hi = GetModuleHandleA(0);
  WNDCLASSA wc;
  zero(&wc, sizeof wc);
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hi;
  wc.lpszClassName = "IntegWnd";
  RegisterClassA(&wc);
  g_wnd = CreateWindowExA(0, "IntegWnd", "Integrated", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                          60, 60, W + 16, H + 39, 0, 0, hi, 0);
  ShowWindow(g_wnd, SW_SHOW);
  g_ui_tid = (LONG)GetCurrentThreadId();
  g_presented = CreateEventA(0, FALSE, FALSE, 0);
  g_stop = CreateEventA(0, TRUE, FALSE, 0);

  LPDIRECTDRAW dd = 0;
  emit("integ_dd_create", 0, U(DirectDrawCreate(0, &dd, 0)), 8);
  emit("integ_dd_coop", 0, U(IDirectDraw_SetCooperativeLevel(dd, g_wnd, DDSCL_NORMAL)), 8);
  DDSURFACEDESC d;
  zero(&d, sizeof d);
  d.dwSize = sizeof d;
  d.dwFlags = DDSD_CAPS;
  d.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
  emit("integ_dd_primary", 0, U(IDirectDraw_CreateSurface(dd, &d, &g_prim, 0)), 8);
  zero(&d, sizeof d);
  d.dwSize = sizeof d;
  d.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
  d.dwWidth = W;
  d.dwHeight = H;
  d.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
  emit("integ_dd_back", 0, U(IDirectDraw_CreateSurface(dd, &d, &g_back, 0)), 8);
  IDirectDrawClipper* clip = 0;
  IDirectDraw_CreateClipper(dd, 0, &clip, 0);
  IDirectDrawClipper_SetHWnd(clip, 0, g_wnd);
  IDirectDrawSurface_SetClipper(g_prim, clip);
  DDSURFACEDESC pf;
  zero(&pf, sizeof pf);
  pf.dwSize = sizeof pf;
  IDirectDrawSurface_GetSurfaceDesc(g_back, &pf);
  emit("integ_dd_bpp", 0, pf.ddpfPixelFormat.dwRGBBitCount, 8);

  LPDIRECTINPUTA di = 0;
  emit("integ_di_create", 0, U(DirectInputCreateA(hi, 0x0300, &di, 0)), 8);
  if (di) {
    emit("integ_di_device", 0, U(IDirectInput_CreateDevice(di, &GUID_SysMouse, &g_mouse, 0)), 8);
    // c_dfDIMouse by hand: three axes and four buttons.
    static DIOBJECTDATAFORMAT objs[7];
    static DIDATAFORMAT fmt;
    const GUID* ids[3] = {&GUID_XAxis, &GUID_YAxis, &GUID_ZAxis};
    for (int i = 0; i < 3; i++) {
      objs[i].pguid = ids[i];
      objs[i].dwOfs = (DWORD)(i * 4);
      objs[i].dwType = DIDFT_AXIS | DIDFT_ANYINSTANCE | (i == 2 ? DIDFT_OPTIONAL : 0);
    }
    for (int i = 0; i < 4; i++) {
      objs[3 + i].dwOfs = (DWORD)(12 + i);
      objs[3 + i].dwType = DIDFT_BUTTON | DIDFT_ANYINSTANCE;
    }
    fmt.dwSize = sizeof fmt;
    fmt.dwObjSize = sizeof(DIOBJECTDATAFORMAT);
    fmt.dwFlags = DIDF_RELAXIS;
    fmt.dwDataSize = 16;
    fmt.dwNumObjs = 7;
    fmt.rgodf = objs;
    emit("integ_di_format", 0, U(IDirectInputDevice_SetDataFormat(g_mouse, &fmt)), 8);
    emit("integ_di_coop", 0, U(IDirectInputDevice_SetCooperativeLevel(
                                  g_mouse, g_wnd, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE)), 8);
    emit("integ_di_acquire", 0, U(IDirectInputDevice_Acquire(g_mouse)), 8);
  }

  // 4. Sound.
  LPDIRECTSOUND ds = 0;
  IDirectSoundBuffer* snd = start_audio(&ds);

  // 5. Render thread and window thread, until the render thread is done.
  DWORD tid;
  SetTimer(g_wnd, 1, 30000, 0);  // safety net
  HANDLE rt = CreateThread(0, 0, render_thread, 0, 0, &tid);
  MSG msg;
  while (GetMessageA(&msg, 0, 0, 0) > 0) DispatchMessageA(&msg);
  KillTimer(g_wnd, 1);
  emit("integ_render_exit", 0, WaitForSingleObject(rt, 10000), 8);
  DWORD code = 99;
  GetExitCodeThread(rt, &code);
  emit("integ_render_code", 0, code, 8);
  emit("integ_frames_presented", 0, (uint32_t)g_presents, 8);
  emit("integ_blt_failures", 0, (uint32_t)g_blt_bad, 8);
  emit("integ_mouse_polls", 0, (uint32_t)g_polls, 8);
  emit("integ_done_on_ui_thread", 0, g_done && g_done_tid == g_ui_tid, 1);
  emit("integ_timeout", 0, (uint32_t)g_timeout, 8);
  emit("integ_final_frame_hash", 0, back_hash(), 16);

  // 6. Graceful shutdown: every object is released, in reverse order.
  if (snd) {
    emit("integ_audio_stop", 0, U(IDirectSoundBuffer_Stop(snd)), 8);
    emit("integ_release_audio_buffer", 0, IDirectSoundBuffer_Release(snd), 8);
    emit("integ_release_audio", 0, IDirectSound_Release(ds), 8);
  }
  if (g_mouse) {
    emit("integ_di_unacquire", 0, U(IDirectInputDevice_Unacquire(g_mouse)), 8);
    emit("integ_release_mouse", 0, IDirectInputDevice_Release(g_mouse), 8);
  }
  if (di) emit("integ_release_di", 0, IDirectInput_Release(di), 8);
  IDirectDrawSurface_SetClipper(g_prim, 0);
  emit("integ_release_clipper", 0, IDirectDrawClipper_Release(clip), 8);
  emit("integ_release_back", 0, IDirectDrawSurface_Release(g_back), 8);
  emit("integ_release_primary", 0, IDirectDrawSurface_Release(g_prim), 8);
  emit("integ_release_dd", 0, IDirectDraw_Release(dd), 8);
  emit("integ_destroy_window", 0, DestroyWindow(g_wnd), 8);
  emit("integ_shutdown", 0, 1, 1);
}
