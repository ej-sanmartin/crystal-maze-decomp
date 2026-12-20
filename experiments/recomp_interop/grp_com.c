// Fixture group "com": COM initialisation, registry-driven activation of an
// in-process server (isrv.dll), class factories, BSTR/VARIANT lifetime
// across modules, and error HRESULTs. Every result is a record diffed
// against Wine's. Original code.
#include "com_ids.h"

#define IMPORT __declspec(dllimport)
IMPORT int32_t WINAPI_ CoInitialize(void*);
IMPORT int32_t WINAPI_ CoInitializeEx(void*, DWORD_);
IMPORT void WINAPI_ CoUninitialize(void);
IMPORT int32_t WINAPI_ CoCreateInstance(const GUID_*, void*, DWORD_, const GUID_*, void**);
IMPORT int32_t WINAPI_ CoGetClassObject(const GUID_*, DWORD_, void*, const GUID_*, void**);
IMPORT int32_t WINAPI_ CLSIDFromProgID(const WCHAR_*, GUID_*);
IMPORT int32_t WINAPI_ CLSIDFromString(const WCHAR_*, GUID_*);
IMPORT int32_t WINAPI_ ProgIDFromCLSID(const GUID_*, WCHAR_**);
IMPORT void WINAPI_ CoTaskMemFree(void*);
IMPORT BSTR_ WINAPI_ SysAllocString(const WCHAR_*);
IMPORT BSTR_ WINAPI_ SysAllocStringByteLen(const char*, uint32_t);
IMPORT uint32_t WINAPI_ SysStringLen(BSTR_);
IMPORT uint32_t WINAPI_ SysStringByteLen(BSTR_);
IMPORT void WINAPI_ SysFreeString(BSTR_);
IMPORT void WINAPI_ VariantInit(VARIANT_*);
IMPORT int32_t WINAPI_ VariantClear(VARIANT_*);
IMPORT int32_t WINAPI_ VariantCopy(VARIANT_*, const VARIANT_*);

#define CTX_INPROC 1
#define CTX_LOCAL 4
typedef int32_t (WINAPI_* hr_fn)(void);
typedef int32_t (WINAPI_* gco_fn)(const GUID_*, const GUID_*, void**);

static uint32_t same(const void* a, const void* b, int n) {
  const uint8_t* x = (const uint8_t*)a;
  const uint8_t* y = (const uint8_t*)b;
  for (int i = 0; i < n; i++)
    if (x[i] != y[i]) return 0;
  return 1;
}
static uint64_t wfnv(const WCHAR_* s, uint32_t n) { return fnv(s, n * 2); }
static const WCHAR_ kHello[] = {'h', 'e', 'l', 'l', 'o', 0};
static const WCHAR_ kProgId[] = {'I', 'n', 't', 'e', 'r', 'o', 'p', '.', 'S', 'e', 'r', 'v',
                                 'e', 'r', '.', '1', 0};
static const WCHAR_ kBraced[] = {'{', '7', 'A', '3', 'B', '1', 'C', '2', '0', '-', '5', 'D',
                                 '4', 'E', '-', '4', 'F', '6', '0', '-', '8', 'A', '9', '1',
                                 '-', '0', 'B', '2', 'C', '3', 'D', '4', 'E', '5', 'F', '6',
                                 '0', '}', 0};

void run_typelib(void*);
void run_typelib_unregistered(void);

static void run_init(void) {
  void* p = (void*)0xdeadbeef;
  emit("com_cci_uninit", 0, (uint32_t)CoCreateInstance(&CLSID_Interop, 0, CTX_INPROC,
                                                      &IID_IInterop, &p), 8);
  emit("com_cci_uninit_out", 0, p == 0, 1);
  emit("com_init_first", 0, (uint32_t)CoInitialize(0), 8);
  emit("com_init_again", 0, (uint32_t)CoInitialize(0), 8);          // S_FALSE
  emit("com_init_mode_change", 0, (uint32_t)CoInitializeEx(0, 0), 8);  // CHANGED_MODE
  CoUninitialize();
  CoUninitialize();
  emit("com_cci_after_uninit", 0, (uint32_t)CoCreateInstance(&CLSID_Interop, 0, CTX_INPROC,
                                                            &IID_IInterop, &p), 8);
  emit("com_init_sta", 0, (uint32_t)CoInitializeEx(0, 2), 8);
}

static void run_registered(void) {
  void* lib = LoadLibraryA("isrv.dll");
  hr_fn reg = (hr_fn)GetProcAddress(lib, "DllRegisterServer");
  hr_fn unreg = (hr_fn)GetProcAddress(lib, "DllUnregisterServer");
  gco_fn dgco = (gco_fn)GetProcAddress(lib, "DllGetClassObject");
  hr_fn can_unload = (hr_fn)GetProcAddress(lib, "DllCanUnloadNow");
  emit("com_server_loaded", 0, lib && reg && unreg && dgco && can_unload, 1);
  unreg();  // clean up what an earlier aborted run may have left

  void* p = (void*)0xdeadbeef;
  emit("com_notreg_cci", 0, (uint32_t)CoCreateInstance(&CLSID_Interop, 0, CTX_INPROC,
                                                      &IID_IInterop, &p), 8);
  emit("com_notreg_out", 0, p == 0, 1);
  GUID_ g;
  emit("com_notreg_progid", 0, (uint32_t)CLSIDFromProgID(kProgId, &g), 8);
  emit("com_dgco_wrong_clsid", 0, (uint32_t)dgco(&IID_IInterop, &IID_IUnknown_, &p), 8);

  emit("com_register", 0, (uint32_t)reg(), 8);
  emit("com_progid_to_clsid", 0, (uint32_t)CLSIDFromProgID(kProgId, &g) | (same(&g, &CLSID_Interop, 16) << 31), 8);
  emit("com_string_from_progid", 0, (uint32_t)CLSIDFromString(kProgId, &g) |
                                        (same(&g, &CLSID_Interop, 16) << 31), 8);
  emit("com_string_braced", 0, (uint32_t)CLSIDFromString(kBraced, &g) |
                                   (same(&g, &CLSID_Interop, 16) << 31), 8);
  WCHAR_* back = 0;
  int32_t hr = ProgIDFromCLSID(&CLSID_Interop, &back);
  emit("com_clsid_to_progid", hr, hr ? 0 : wfnv(back, 16), 16);
  if (back) CoTaskMemFree(back);

  run_typelib(lib);
  emit("com_cci_local_only", 0, (uint32_t)CoCreateInstance(&CLSID_Interop, 0, CTX_LOCAL,
                                                          &IID_IInterop, &p), 8);
  IInterop* o = 0;
  emit("com_cci", 0, (uint32_t)CoCreateInstance(&CLSID_Interop, 0, CTX_INPROC, &IID_IInterop,
                                               (void**)&o), 8);
  if (!o) return;
  int32_t sum = 0, calls = 0;
  emit("com_add", 0, (uint32_t)o->vt->Add(o, 2, 3, &sum) | (uint64_t)(uint32_t)sum << 32, 16);
  emit("com_addref", 0, o->vt->AddRef(o), 8);   // 2
  emit("com_release", 0, o->vt->Release(o), 8);  // 1

  void* u = 0;
  emit("com_qi_unknown", 0, (uint32_t)o->vt->QueryInterface(o, &IID_IUnknown_, &u), 8);
  emit("com_qi_identity", 0, u == (void*)o, 1);
  ((IInterop*)u)->vt->Release(u);
  void* bad = (void*)0xdeadbeef;
  emit("com_qi_unrelated", 0, (uint32_t)o->vt->QueryInterface(o, &IID_IUnrelated, &bad), 8);
  emit("com_qi_unrelated_out", 0, bad == 0, 1);
  emit("com_cci_unrelated", 0, (uint32_t)CoCreateInstance(&CLSID_Interop, 0, CTX_INPROC,
                                                         &IID_IUnrelated, &bad), 8);

  // BSTRs cross the module boundary: allocated here, grown and returned by
  // the server's code, freed here.
  BSTR_ in = SysAllocString(kHello), out = 0;
  emit("com_bstr_len", 0, SysStringLen(in) | (uint64_t)SysStringByteLen(in) << 32, 16);
  emit("com_echo", 0, (uint32_t)o->vt->Echo(o, in, &out), 8);
  emit("com_echo_len", 0, SysStringLen(out), 8);
  emit("com_echo_text", 0, wfnv(out, SysStringLen(out)), 16);
  emit("com_echo_nul", 0, out[SysStringLen(out)] == 0, 1);
  SysFreeString(in);
  SysFreeString(out);
  emit("com_echo_null", 0, (uint32_t)o->vt->Echo(o, 0, &out) |
                               (uint64_t)SysStringLen(out) << 32, 16);
  SysFreeString(out);
  BSTR_ odd = SysAllocStringByteLen("abc", 3);
  emit("com_bstr_odd", 0, SysStringByteLen(odd) | (uint64_t)SysStringLen(odd) << 32, 16);
  SysFreeString(odd);
  emit("com_bstr_null", 0, SysStringLen(0) | (uint64_t)SysStringByteLen(0) << 32, 16);

  // VARIANT ownership: the server fills it, copies and clears happen here.
  VARIANT_ v, w;
  for (int i = 0; i < 16; i++) ((uint8_t*)&v)[i] = 0xAA;
  VariantInit(&v);
  emit("com_variant_init", 0, v.vt, 4);
  emit("com_variant_get", 0, (uint32_t)o->vt->GetVariant(o, &v) | (uint64_t)v.vt << 32, 16);
  emit("com_variant_text", 0, wfnv(v.u.b, SysStringLen(v.u.b)), 16);
  VariantInit(&w);
  emit("com_variant_copy", 0, (uint32_t)VariantCopy(&w, &v) | (uint64_t)w.vt << 32, 16);
  emit("com_variant_copy_distinct", 0, w.u.b != v.u.b && wfnv(w.u.b, 7) == wfnv(v.u.b, 7), 1);
  emit("com_variant_clear", 0, (uint32_t)VariantClear(&v) | (uint64_t)v.vt << 32, 16);
  emit("com_variant_clear2", 0, (uint32_t)VariantClear(&w) | (uint64_t)w.vt << 32, 16);
  w.vt = 3;
  w.u.l = 1234;
  emit("com_variant_copy_i4", 0, (uint32_t)VariantCopy(&v, &w) | (uint64_t)(uint32_t)v.u.l << 32, 16);
  v.vt = 0x7f;
  emit("com_variant_bad_vt", 0, (uint32_t)VariantClear(&v), 8);

  emit("com_counter", 0, (uint32_t)o->vt->Counter(o, &calls) | (uint64_t)(uint32_t)calls << 32, 16);

  // The class object directly, the factory's own contract, aggregation.
  IClassFactory_* f = 0;
  emit("com_gco", 0, (uint32_t)CoGetClassObject(&CLSID_Interop, CTX_INPROC, 0,
                                               &IID_IClassFactory_, (void**)&f), 8);
  if (f) {
    IInterop* o2 = 0;
    emit("com_factory_create", 0, (uint32_t)f->vt->CreateInstance(f, 0, &IID_IInterop,
                                                                (void**)&o2), 8);
    emit("com_factory_distinct", 0, o2 && o2 != o, 1);
    emit("com_factory_lock", 0, (uint32_t)f->vt->LockServer(f, 1), 8);
    emit("com_can_unload_busy", 0, (uint32_t)can_unload(), 8);  // objects alive: S_FALSE
    f->vt->LockServer(f, 0);
    emit("com_factory_aggregate", 0, (uint32_t)f->vt->CreateInstance(f, (void*)o, &IID_IInterop,
                                                                   (void**)&bad), 8);
    if (o2) o2->vt->Release(o2);
    f->vt->Release(f);
  }
  emit("com_gco_unknown_clsid", 0, (uint32_t)CoGetClassObject(&IID_IInterop, CTX_INPROC, 0,
                                                             &IID_IClassFactory_, &bad), 8);
  emit("com_gco_unknown_out", 0, bad == 0, 1);
  emit("com_release_last", 0, o->vt->Release(o), 8);  // 0: destroyed
  emit("com_can_unload_idle", 0, (uint32_t)can_unload(), 8);  // S_OK

  emit("com_unregister", 0, (uint32_t)unreg(), 8);
  run_typelib_unregistered();
  emit("com_cci_unregistered", 0, (uint32_t)CoCreateInstance(&CLSID_Interop, 0, CTX_INPROC,
                                                            &IID_IInterop, &bad), 8);
  CoUninitialize();
}

void run_com(void) {
  run_init();
  run_registered();
}
