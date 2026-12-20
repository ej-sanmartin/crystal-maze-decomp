// The in-process COM server fixture: one class (CLSID_Interop) with a class
// factory and an IInterop object, the four standard DLL entry points, and
// self-registration. It imports oleaut32 by ordinal, as retail binaries do
// (isrv_imports.def). Original code.
#include "com_ids.h"

// Exported through isrv.def (plain names for stdcall functions).
#define EXPORT __attribute__((noinline, used))
#define IMPORT __declspec(dllimport)
IMPORT void* WINAPI_ CoTaskMemAlloc(DWORD_);
IMPORT void WINAPI_ CoTaskMemFree(void*);
IMPORT BSTR_ WINAPI_ SysAllocStringLen(const WCHAR_*, uint32_t);
IMPORT uint32_t WINAPI_ SysStringLen(BSTR_);
IMPORT int32_t WINAPI_ VariantClear(VARIANT_*);
IMPORT int32_t WINAPI_ LoadTypeLib(const WCHAR_*, void**);
IMPORT int32_t WINAPI_ RegisterTypeLib(void*, const WCHAR_*, const WCHAR_*);
IMPORT int32_t WINAPI_ UnRegisterTypeLib(const GUID_*, uint16_t, uint16_t, uint32_t, int32_t);
IMPORT DWORD_ WINAPI_ GetModuleFileNameA(void*, char*, DWORD_);
IMPORT DWORD_ WINAPI_ RegCreateKeyExA(void*, const char*, DWORD_, char*, DWORD_, DWORD_,
                                      void*, void**, DWORD_*);
IMPORT DWORD_ WINAPI_ RegSetValueExA(void*, const char*, DWORD_, DWORD_, const void*, DWORD_);
IMPORT DWORD_ WINAPI_ RegCloseKey(void*);
IMPORT DWORD_ WINAPI_ RegDeleteKeyA(void*, const char*);

static void* g_self;
static int32_t g_objects, g_locks;

static int same_guid(const GUID_* a, const GUID_* b) {
  const uint8_t* x = (const uint8_t*)a;
  const uint8_t* y = (const uint8_t*)b;
  for (int i = 0; i < 16; i++)
    if (x[i] != y[i]) return 0;
  return 1;
}
static uint32_t str_len(const char* s) {
  uint32_t n = 0;
  while (s[n]) n++;
  return n;
}

typedef struct { const IInteropVtbl* vt; int32_t refs, calls; } Obj;

static int32_t WINAPI_ o_qi(void* self, const GUID_* iid, void** out) {
  if (same_guid(iid, &IID_IUnknown_) || same_guid(iid, &IID_IInterop)) {
    *out = self;
    ((Obj*)self)->vt->AddRef(self);
    return 0;
  }
  *out = 0;
  return (int32_t)0x80004002;  // E_NOINTERFACE
}
static uint32_t WINAPI_ o_addref(void* self) { return (uint32_t)++((Obj*)self)->refs; }
static uint32_t WINAPI_ o_release(void* self) {
  Obj* o = (Obj*)self;
  uint32_t n = (uint32_t)--o->refs;
  if (!n) {
    g_objects--;
    CoTaskMemFree(o);
  }
  return n;
}
static int32_t WINAPI_ o_add(void* self, int32_t a, int32_t b, int32_t* out) {
  ((Obj*)self)->calls++;
  *out = a + b;
  return 0;
}
// *out = "echo:" + in: the BSTR is allocated here, freed by the caller.
static int32_t WINAPI_ o_echo(void* self, BSTR_ in, BSTR_* out) {
  ((Obj*)self)->calls++;
  static const WCHAR_ pre[] = {'e', 'c', 'h', 'o', ':'};
  uint32_t n = SysStringLen(in);
  BSTR_ r = SysAllocStringLen(0, n + 5);
  for (int i = 0; i < 5; i++) r[i] = pre[i];
  for (uint32_t i = 0; i < n; i++) r[5 + i] = in[i];
  *out = r;
  return 0;
}
static int32_t WINAPI_ o_getvariant(void* self, VARIANT_* out) {
  ((Obj*)self)->calls++;
  static const WCHAR_ text[] = {'v', 'a', 'r', 'i', 'a', 'n', 't'};
  out->vt = 8;  // VT_BSTR
  out->u.b = SysAllocStringLen(text, 7);
  return 0;
}
static int32_t WINAPI_ o_counter(void* self, int32_t* out) {
  *out = ((Obj*)self)->calls;
  return 0;
}
static const IInteropVtbl g_obj_vt = {o_qi, o_addref, o_release, o_add,
                                      o_echo, o_getvariant, o_counter};

static IClassFactory_ g_factory;
static int32_t WINAPI_ f_qi(void* self, const GUID_* iid, void** out) {
  if (same_guid(iid, &IID_IUnknown_) || same_guid(iid, &IID_IClassFactory_)) {
    *out = self;
    return 0;
  }
  *out = 0;
  return (int32_t)0x80004002;
}
static uint32_t WINAPI_ f_addref(void* self) { (void)self; return 2; }
static uint32_t WINAPI_ f_release(void* self) { (void)self; return 1; }
static int32_t WINAPI_ f_create(void* self, void* outer, const GUID_* iid, void** out) {
  (void)self;
  *out = 0;
  if (outer) return (int32_t)0x80040110;  // CLASS_E_NOAGGREGATION
  Obj* o = (Obj*)CoTaskMemAlloc(sizeof(Obj));
  o->vt = &g_obj_vt;
  o->refs = 1;
  o->calls = 0;
  g_objects++;
  int32_t hr = o_qi(o, iid, out);
  o_release(o);  // the QI reference, if any, keeps it alive
  return hr;
}
static int32_t WINAPI_ f_lock(void* self, int32_t lock) {
  (void)self;
  g_locks += lock ? 1 : -1;
  return 0;
}
static const IClassFactoryVtbl g_factory_vt = {f_qi, f_addref, f_release, f_create, f_lock};

EXPORT int32_t WINAPI_ DllGetClassObject(const GUID_* clsid, const GUID_* iid, void** out) {
  *out = 0;
  if (!same_guid(clsid, &CLSID_Interop)) return (int32_t)0x80040111;  // CLASS_E_CLASSNOTAVAILABLE
  g_factory.vt = &g_factory_vt;
  return f_qi(&g_factory, iid, out);
}
EXPORT int32_t WINAPI_ DllCanUnloadNow(void) { return g_objects || g_locks ? 1 : 0; }

static void put_hex(char* o, uint32_t v, int digits) {
  static const char d[] = "0123456789ABCDEF";
  for (int i = 0; i < digits; i++) o[i] = d[(v >> (4 * (digits - 1 - i))) & 15];
}
static void clsid_string(char* o) {  // "{7A3B1C20-...}" for CLSID_Interop
  const GUID_* g = &CLSID_Interop;
  o[0] = '{';
  put_hex(o + 1, g->d1, 8); o[9] = '-';
  put_hex(o + 10, g->d2, 4); o[14] = '-';
  put_hex(o + 15, g->d3, 4); o[19] = '-';
  put_hex(o + 20, (uint32_t)g->d4[0] << 8 | g->d4[1], 4); o[24] = '-';
  for (int i = 0; i < 6; i++) put_hex(o + 25 + 2 * i, g->d4[2 + i], 2);
  o[37] = '}';
  o[38] = 0;
}
static void cat(char* o, const char* a, const char* b) {
  while (*a) *o++ = *a++;
  while (*b) *o++ = *b++;
  *o = 0;
}
static int set_value(const char* key, const char* name, const char* value) {
  void* h = 0;
  DWORD_ disp;
  if (RegCreateKeyExA((void*)0x80000000, key, 0, 0, 0, 0xF003F, 0, &h, &disp)) return 1;
  int bad = RegSetValueExA(h, name, 0, 1, value, str_len(value) + 1) != 0;
  RegCloseKey(h);
  return bad;
}
// Registers isrv.tlb (next to the DLL) the way ATL servers do.
static int register_typelib(const char* dll_path) {
  WCHAR_ wide[260];
  uint32_t n = 0;
  while (dll_path[n] && n < 255) {
    wide[n] = (WCHAR_)(uint8_t)dll_path[n];
    n++;
  }
  wide[n] = 0;
  if (n < 3) return 1;
  wide[n - 3] = 't';
  wide[n - 2] = 'l';
  wide[n - 1] = 'b';
  struct { const void* qi; const void* addref; uint32_t (WINAPI_* release)(void*); }** tl = 0;
  if (LoadTypeLib(wide, (void**)&tl)) return 1;
  int bad = RegisterTypeLib(tl, wide, 0) != 0;
  (*tl)->release(tl);
  return bad;
}
// Writes the class registration (CLSID, InprocServer32, ProgID) and the
// type library.
EXPORT int32_t WINAPI_ DllRegisterServer(void) {
  char id[40], key[160], path[260];
  clsid_string(id);
  GetModuleFileNameA(g_self, path, sizeof path);
  int bad = 0;
  cat(key, "CLSID\\", id);
  bad |= set_value(key, 0, "Interop Server");
  cat(key, key, "\\InprocServer32");
  bad |= set_value(key, 0, path);
  bad |= set_value(key, "ThreadingModel", "Both");
  cat(key, "CLSID\\", id);
  cat(key, key, "\\ProgID");
  bad |= set_value(key, 0, PROGID_INTEROP);
  bad |= set_value(PROGID_INTEROP, 0, "Interop Server");
  cat(key, PROGID_INTEROP, "\\CLSID");
  bad |= set_value(key, 0, id);
  bad |= register_typelib(path);
  return bad ? (int32_t)0x80004005 : 0;
}
EXPORT int32_t WINAPI_ DllUnregisterServer(void) {
  char id[40], base[160], key[200];
  clsid_string(id);
  cat(base, "CLSID\\", id);
  cat(key, base, "\\InprocServer32"); RegDeleteKeyA((void*)0x80000000, key);
  cat(key, base, "\\ProgID"); RegDeleteKeyA((void*)0x80000000, key);
  RegDeleteKeyA((void*)0x80000000, base);
  cat(key, PROGID_INTEROP, "\\CLSID"); RegDeleteKeyA((void*)0x80000000, key);
  RegDeleteKeyA((void*)0x80000000, PROGID_INTEROP);
  UnRegisterTypeLib(&LIBID_Interop, 1, 0, 0, 1);  // SYS_WIN32
  return 0;
}
int WINAPI_ mod_entry(void* h, uint32_t reason, void* r) {
  (void)r;
  if (reason == 1) g_self = h;
  return 1;
}
