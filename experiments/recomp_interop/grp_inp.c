// Fixture group "inp": legacy DirectInput (dinput.dll): DirectInputCreateA
// and Ex at DirectX 3, 5 and 7 versions with and without an instance
// handle, IDirectInput/2/7 and IDirectInputDevice/2/7 interfaces, DirectX 3
// structure sizes, a self-built data format, mouse and keyboard
// acquisition, polling, buffered data, an event notification, cooperative
// levels and focus loss. Records are diffed against Wine's; no value
// depends on real input. Original code.
#define WIN32_LEAN_AND_MEAN
#define INITGUID
#define DIRECTINPUT_VERSION 0x0700
#include <windows.h>
#include <dinput.h>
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

// Mouse (c_dfDIMouse layout) and keyboard data formats, built by hand.
static DIOBJECTDATAFORMAT g_mouse_objs[7], g_key_objs[256];
static DIDATAFORMAT g_mouse_fmt, g_key_fmt;

static void build_formats(void) {
  const GUID* ids[3] = {&GUID_XAxis, &GUID_YAxis, &GUID_ZAxis};
  for (int i = 0; i < 3; i++) {
    g_mouse_objs[i].pguid = ids[i];
    g_mouse_objs[i].dwOfs = (DWORD)(i * 4);
    g_mouse_objs[i].dwType = DIDFT_AXIS | DIDFT_ANYINSTANCE | (i == 2 ? DIDFT_OPTIONAL : 0);
  }
  for (int i = 0; i < 4; i++) {
    g_mouse_objs[3 + i].pguid = 0;
    g_mouse_objs[3 + i].dwOfs = (DWORD)(12 + i);
    g_mouse_objs[3 + i].dwType = DIDFT_BUTTON | DIDFT_ANYINSTANCE;
  }
  g_mouse_fmt.dwSize = sizeof g_mouse_fmt;
  g_mouse_fmt.dwObjSize = sizeof(DIOBJECTDATAFORMAT);
  g_mouse_fmt.dwFlags = DIDF_RELAXIS;
  g_mouse_fmt.dwDataSize = 16;
  g_mouse_fmt.dwNumObjs = 7;
  g_mouse_fmt.rgodf = g_mouse_objs;
  for (int i = 0; i < 256; i++) {
    g_key_objs[i].pguid = &GUID_Key;
    g_key_objs[i].dwOfs = (DWORD)i;
    g_key_objs[i].dwType = DIDFT_OPTIONAL | DIDFT_BUTTON | DIDFT_ANYINSTANCE;
  }
  g_key_fmt.dwSize = sizeof g_key_fmt;
  g_key_fmt.dwObjSize = sizeof(DIOBJECTDATAFORMAT);
  g_key_fmt.dwFlags = DIDF_ABSAXIS;
  g_key_fmt.dwDataSize = 256;
  g_key_fmt.dwNumObjs = 256;
  g_key_fmt.rgodf = g_key_objs;
}

static int g_enum_count;
static DWORD g_enum_type, g_enum_size;
static BOOL CALLBACK enum_cb(const DIDEVICEINSTANCEA* d, void* ref) {
  g_enum_count++;
  g_enum_type = d->dwDevType;
  g_enum_size = d->dwSize;
  return (BOOL)(ref != 0);  // DIENUM_CONTINUE only when asked
}

static void run_create(HINSTANCE hi) {
  LPDIRECTINPUTA di = 0;
  emit("inp_create_null_hinst_0300", 0, U(DirectInputCreateA(0, 0x0300, &di, 0)), 8);
  if (di) IDirectInput_Release(di);
  di = 0;
  emit("inp_create_0300", 0, U(DirectInputCreateA(hi, 0x0300, &di, 0)), 8);
  if (di) IDirectInput_Release(di);
  di = 0;
  emit("inp_create_0500", 0, U(DirectInputCreateA(hi, 0x0500, &di, 0)), 8);
  if (di) IDirectInput_Release(di);
  di = 0;
  emit("inp_create_bad_version", 0, U(DirectInputCreateA(hi, 0x0123, &di, 0)), 8);
  emit("inp_create_bad_version_out", 0, di == 0, 1);
  void* v7 = 0;
  emit("inp_createex_7", 0, U(DirectInputCreateEx(hi, 0x0700, &IID_IDirectInput7A, &v7, 0)), 8);
  if (v7) IDirectInput7_Release((LPDIRECTINPUT7A)v7);
  emit("inp_createex_bad_iid", 0,
       U(DirectInputCreateEx(hi, 0x0700, &IID_IDirectInputDeviceA, &v7, 0)), 8);
}

static void run_enum(LPDIRECTINPUTA di) {
  const DWORD types[] = {DIDEVTYPE_MOUSE, DIDEVTYPE_KEYBOARD};
  for (int i = 0; i < 2; i++) {
    g_enum_count = 0;
    HRESULT hr = IDirectInput_EnumDevices(di, types[i], enum_cb, (void*)1, DIEDFL_ALLDEVICES);
    emit(i ? "inp_enum_keyboard" : "inp_enum_mouse", 0,
         U(hr) | (uint64_t)g_enum_count << 32, 16);
    emit(i ? "inp_enum_keyboard_type" : "inp_enum_mouse_type", 0, g_enum_type & 0xFF, 8);
    emit(i ? "inp_enum_keyboard_size" : "inp_enum_mouse_size", 0, g_enum_size, 8);
  }
  g_enum_count = 0;
  IDirectInput_EnumDevices(di, DIDEVTYPE_MOUSE, enum_cb, 0, DIEDFL_ALLDEVICES);
  emit("inp_enum_stop_after_first", 0, g_enum_count, 8);
  emit("inp_status_mouse", 0, U(IDirectInput_GetDeviceStatus(di, &GUID_SysMouse)), 8);
  emit("inp_status_unknown", 0, U(IDirectInput_GetDeviceStatus(di, &IID_IUnknown)), 8);
}

static void run_device(LPDIRECTINPUTA di, HWND hwnd, const GUID* guid, const char* tag) {
  char n[48];
#define REC(what, val) \
  do { \
    int k = 0; \
    for (const char* a = "inp_"; *a;) n[k++] = *a++; \
    for (const char* a = tag; *a;) n[k++] = *a++; \
    n[k++] = '_'; \
    for (const char* a = what; *a;) n[k++] = *a++; \
    n[k] = 0; \
    emit(n, 0, (val), 8); \
  } while (0)
  LPDIRECTINPUTDEVICEA dev = 0;
  REC("create", U(IDirectInput_CreateDevice(di, guid, &dev, 0)));
  if (!dev) return;
  const int kb = guid == &GUID_SysKeyboard;
  void* other = 0;
  REC("qi_device2", U(IDirectInputDevice_QueryInterface(dev, &IID_IDirectInputDevice2A, &other)));
  if (other) IDirectInputDevice_Release((LPDIRECTINPUTDEVICEA)other);
  other = 0;
  REC("qi_device7", U(IDirectInputDevice_QueryInterface(dev, &IID_IDirectInputDevice7A, &other)));
  if (other) IDirectInputDevice_Release((LPDIRECTINPUTDEVICEA)other);

  DIDEVCAPS caps;
  zero(&caps, sizeof caps);
  caps.dwSize = 24;  // DIDEVCAPS_DX3
  REC("caps_dx3", U(IDirectInputDevice_GetCapabilities(dev, &caps)));
  REC("caps_dx3_flags", caps.dwFlags & 1);
  REC("caps_dx3_type", caps.dwDevType & 0xFF);
  zero(&caps, sizeof caps);
  caps.dwSize = sizeof caps;
  REC("caps_dx5", U(IDirectInputDevice_GetCapabilities(dev, &caps)));
  REC("caps_dx5_buttons", caps.dwButtons);
  REC("caps_dx5_axes", caps.dwAxes);
  caps.dwSize = 30;
  REC("caps_bad_size", U(IDirectInputDevice_GetCapabilities(dev, &caps)));

  DIDEVICEINSTANCEA inst;
  zero(&inst, sizeof inst);
  inst.dwSize = 560;  // DIDEVICEINSTANCE_DX3
  REC("info_dx3", U(IDirectInputDevice_GetDeviceInfo(dev, &inst)));
  REC("info_dx3_type", inst.dwDevType & 0xFF);
  zero(&inst, sizeof inst);
  inst.dwSize = sizeof inst;
  REC("info_dx5", U(IDirectInputDevice_GetDeviceInfo(dev, &inst)));
  inst.dwSize = 100;
  REC("info_bad_size", U(IDirectInputDevice_GetDeviceInfo(dev, &inst)));

  REC("acquire_no_format", U(IDirectInputDevice_Acquire(dev)));
  REC("set_coop_foreground", U(IDirectInputDevice_SetCooperativeLevel(
                                  dev, hwnd, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE)));
  REC("set_format", U(IDirectInputDevice_SetDataFormat(dev, kb ? &g_key_fmt : &g_mouse_fmt)));
  DIPROPDWORD pd;
  pd.diph.dwSize = sizeof pd;
  pd.diph.dwHeaderSize = sizeof pd.diph;
  pd.diph.dwObj = 0;
  pd.diph.dwHow = DIPH_DEVICE;
  pd.dwData = 16;
  REC("set_buffer_size", U(IDirectInputDevice_SetProperty(dev, DIPROP_BUFFERSIZE, &pd.diph)));
  HANDLE ev = CreateEventA(0, FALSE, FALSE, 0);
  REC("set_event", U(IDirectInputDevice_SetEventNotification(dev, ev)));
  REC("acquire", U(IDirectInputDevice_Acquire(dev)));
  REC("acquire_again", U(IDirectInputDevice_Acquire(dev)));
  REC("poll", U(IDirectInputDevice2_Poll((LPDIRECTINPUTDEVICE2A)dev)));
  uint8_t state[256];
  REC("state_wrong_size", U(IDirectInputDevice_GetDeviceState(dev, 7, state)));
  REC("state", U(IDirectInputDevice_GetDeviceState(dev, kb ? 256 : 16, state)));
  DIDEVICEOBJECTDATA od[4];
  DWORD cnt = 4;
  REC("data_dx3_size",
      U(IDirectInputDevice_GetDeviceData(dev, 16, od, &cnt, 0)));
  REC("data_count", cnt);
  REC("event_unsignalled", WaitForSingleObject(ev, 0));
  REC("unacquire", U(IDirectInputDevice_Unacquire(dev)));
  REC("unacquire_again", U(IDirectInputDevice_Unacquire(dev)));
  REC("state_unacquired", U(IDirectInputDevice_GetDeviceState(dev, kb ? 256 : 16, state)));
  REC("reacquire", U(IDirectInputDevice_Acquire(dev)));
  REC("state_reacquired", U(IDirectInputDevice_GetDeviceState(dev, kb ? 256 : 16, state)));
  REC("clear_event", U(IDirectInputDevice_SetEventNotification(dev, 0)));
  REC("format_while_acquired",
      U(IDirectInputDevice_SetDataFormat(dev, kb ? &g_key_fmt : &g_mouse_fmt)));
  IDirectInputDevice_Unacquire(dev);
  REC("coop_background",
      U(IDirectInputDevice_SetCooperativeLevel(dev, hwnd, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE)));
  REC("acquire_background", U(IDirectInputDevice_Acquire(dev)));
  REC("state_background", U(IDirectInputDevice_GetDeviceState(dev, kb ? 256 : 16, state)));
  REC("release", IDirectInputDevice_Release(dev));
  CloseHandle(ev);
#undef REC
}

void run_inp(void) {
  build_formats();
  HINSTANCE hi = GetModuleHandleA(0);
  WNDCLASSA wc;
  zero(&wc, sizeof wc);
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hi;
  wc.lpszClassName = "InpWnd";
  RegisterClassA(&wc);
  HWND wnd = CreateWindowExA(0, "InpWnd", "inp", WS_OVERLAPPEDWINDOW, 0, 0, 200, 150, 0, 0, hi, 0);
  ShowWindow(wnd, SW_SHOW);
  pump();

  run_create(hi);
  LPDIRECTINPUTA di = 0;
  if (FAILED(DirectInputCreateA(hi, 0x0300, &di, 0))) {
    emit("inp_setup_failed", 0, 1, 1);
    return;
  }
  void* other = 0;
  emit("inp_qi_input2", 0, U(IDirectInput_QueryInterface(di, &IID_IDirectInput2A, &other)), 8);
  if (other) IDirectInput_Release((LPDIRECTINPUTA)other);
  other = 0;
  emit("inp_qi_input7", 0, U(IDirectInput_QueryInterface(di, &IID_IDirectInput7A, &other)), 8);
  if (other) IDirectInput_Release((LPDIRECTINPUTA)other);
  run_enum(di);
  LPDIRECTINPUTDEVICEA none = 0;
  emit("inp_create_unknown_device", 0, U(IDirectInput_CreateDevice(di, &IID_IUnknown, &none, 0)), 8);
  run_device(di, wnd, &GUID_SysMouse, "mouse");
  run_device(di, wnd, &GUID_SysKeyboard, "kbd");
  IDirectInput_Release(di);
  DestroyWindow(wnd);
}
