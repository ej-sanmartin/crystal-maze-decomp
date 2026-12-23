// Fixture group "com", type library part: LoadRegTypeLib through the
// registry entries isrv.dll's DllRegisterServer wrote, ITypeLib and
// ITypeInfo basics, and the error HRESULTs. Records are diffed against
// Wine's. Original code.
#include "com_ids.h"

#define IMPORT __declspec(dllimport)
IMPORT int32_t WINAPI_ LoadRegTypeLib(const GUID_*, uint16_t, uint16_t, uint32_t, void**);
IMPORT int32_t WINAPI_ LoadTypeLib(const WCHAR_*, void**);
IMPORT int32_t WINAPI_ QueryPathOfRegTypeLib(const GUID_*, uint16_t, uint16_t, uint32_t, BSTR_*);
IMPORT uint32_t WINAPI_ SysStringLen(BSTR_);
IMPORT void WINAPI_ SysFreeString(BSTR_);
IMPORT DWORD_ WINAPI_ GetModuleFileNameA(void*, char*, DWORD_);
IMPORT void* WINAPI_ GetModuleHandleA(const char*);
IMPORT DWORD_ WINAPI_ RegOpenKeyExA(void*, const char*, DWORD_, DWORD_, void**);
IMPORT DWORD_ WINAPI_ RegQueryValueExA(void*, const char*, DWORD_*, DWORD_*, char*, DWORD_*);
IMPORT DWORD_ WINAPI_ RegCloseKey(void*);

#define HKCR ((void*)0x80000000)
static const char kLibid[] = "{7A3B1C22-5D4E-4F60-8A91-0B2C3D4E5F60}";
static const char kIid[] = "{7A3B1C21-5D4E-4F60-8A91-0B2C3D4E5F60}";

static int same16(const void* a, const void* b) {
  const uint8_t* x = (const uint8_t*)a;
  const uint8_t* y = (const uint8_t*)b;
  for (int i = 0; i < 16; i++)
    if (x[i] != y[i]) return 0;
  return 1;
}
static uint64_t bhash(BSTR_ b) { return b ? fnv(b, SysStringLen(b) * 2) : 0; }
static uint32_t rd32(const uint8_t* p) { return *(const uint32_t*)p; }
static uint32_t rd16(const uint8_t* p) { return *(const uint16_t*)p; }

// Default value of HKCR\<key>, hashed; 0xdead if the key is missing.
static uint64_t reg_default(const char* key) {
  void* h = 0;
  char buf[260];
  DWORD_ n = sizeof buf, type = 0;
  if (RegOpenKeyExA(HKCR, key, 0, 0x20019, &h)) return 0xdead;
  DWORD_ rc = RegQueryValueExA(h, 0, 0, &type, buf, &n);
  RegCloseKey(h);
  return rc ? 0xdead0000 + rc : fnv(buf, n);
}

// Writes "Interface\\<IID>" into key; returns its length.
static uint32_t iface_key(char* key) {
  const char head[] = "Interface\\";
  uint32_t k = 0;
  for (; head[k]; k++) key[k] = head[k];
  for (const char* s = kIid; *s; s++) key[k++] = *s;
  key[k] = 0;
  return k;
}

static void check_info(ITypeInfo_* ti, uint32_t kind_expect) {
  uint8_t* a = 0;
  emit("com_ti_attr_hr", kind_expect, (uint32_t)ti->vt->GetTypeAttr(ti, &a), 8);
  if (!a) return;
  emit("com_ti_attr_counts", kind_expect,
       rd16(a + 44) | (uint64_t)rd16(a + 46) << 16 | (uint64_t)rd16(a + 48) << 32 |
           (uint64_t)rd16(a + 50) << 48, 16);
  emit("com_ti_attr_misc", kind_expect, rd32(a + 40) | (uint64_t)rd32(a + 36) << 32, 16);
  emit("com_ti_attr_more", kind_expect,
       rd16(a + 52) | rd16(a + 54) << 16 | (uint64_t)rd16(a + 56) << 32 |
           (uint64_t)rd16(a + 58) << 48, 16);
  emit("com_ti_attr_ids", kind_expect, rd32(a + 16) | (uint64_t)rd32(a + 24) << 32, 16);
  emit("com_ti_attr_ids2", kind_expect, rd32(a + 28) | (uint64_t)rd32(a + 20) << 32, 16);
  emit("com_ti_attr_guid", kind_expect,
       same16(a, kind_expect == 3 ? (const void*)&IID_IInterop : (const void*)&CLSID_Interop), 1);
  ti->vt->ReleaseTypeAttr(ti, a);
}

// LoadTypeLib on a PE file: its TYPELIB resource, number 1 or the one a
// trailing "\n" names. idep_b.dll has none.
static void load_from_module(void* module, uint32_t id, const char* suffix) {
  char path[280];
  uint32_t n = GetModuleFileNameA(module, path, 260);
  for (const char* s = suffix; *s; ++s) path[n++] = *s;
  WCHAR_ wide[280];
  for (uint32_t i = 0; i < n; i++) wide[i] = (uint8_t)path[i];
  wide[n] = 0;
  ITypeLib_* tl = 0;
  emit("com_tl_module", id, (uint32_t)LoadTypeLib(wide, (void**)&tl), 8);
  if (!tl) return;
  emit("com_tl_module_count", id, tl->vt->GetTypeInfoCount(tl), 8);
  tl->vt->Release(tl);
}

void run_funcdesc(ITypeLib_* tl);

void run_typelib(void* isrv) {
  load_from_module(isrv, 0, "");
  load_from_module(isrv, 1, "\\1");
  load_from_module(isrv, 2, "\\9");
  load_from_module(GetModuleHandleA("idep_b.dll"), 3, "");
  ITypeLib_* tl = 0;
  emit("com_tl_load", 0, (uint32_t)LoadRegTypeLib(&LIBID_Interop, 1, 0, 0, (void**)&tl), 8);
  if (!tl) return;
  emit("com_tl_count", 0, tl->vt->GetTypeInfoCount(tl), 8);
  uint8_t* la = 0;
  emit("com_tl_libattr_hr", 0, (uint32_t)tl->vt->GetLibAttr(tl, &la), 8);
  if (la) {
    emit("com_tl_libattr_ids", 0, same16(la, &LIBID_Interop) | (uint64_t)rd16(la + 24) << 8 |
                                      (uint64_t)rd16(la + 26) << 24 | (uint64_t)rd32(la + 20) << 32, 16);
    emit("com_tl_libattr_lcid", 0, rd32(la + 16) | (uint64_t)rd16(la + 28) << 32, 16);
    tl->vt->ReleaseTLibAttr(tl, la);
  }
  BSTR_ name = 0, doc = 0, hf = 0;
  uint32_t ctx = 0xAA;
  emit("com_tl_doc_hr", 0, (uint32_t)tl->vt->GetDocumentation(tl, -1, &name, &doc, &ctx, &hf), 8);
  emit("com_tl_doc_name", 0, bhash(name), 16);
  emit("com_tl_doc_doc", 0, bhash(doc), 16);
  emit("com_tl_doc_misc", 0, ctx | (uint64_t)(hf != 0) << 32, 16);
  SysFreeString(name);
  SysFreeString(doc);
  SysFreeString(hf);
  int32_t kind = 77;
  emit("com_tl_kind0", 0, (uint32_t)tl->vt->GetTypeInfoType(tl, 0, &kind) | (uint64_t)(uint32_t)kind << 32, 16);
  emit("com_tl_kind1", 0, (uint32_t)tl->vt->GetTypeInfoType(tl, 1, &kind) | (uint64_t)(uint32_t)kind << 32, 16);
  emit("com_tl_kind_bad", 0, (uint32_t)tl->vt->GetTypeInfoType(tl, 2, &kind), 8);
  void* none = (void*)0xdeadbeef;
  emit("com_tl_info_bad", 0, (uint32_t)tl->vt->GetTypeInfo(tl, 2, &none), 8);
  emit("com_tl_info_bad_out", 0, none == 0, 1);
  emit("com_tl_guid_bad", 0, (uint32_t)tl->vt->GetTypeInfoOfGuid(tl, &IID_IUnrelated, &none), 8);

  ITypeInfo_* ti = 0;
  emit("com_tl_guid", 0, (uint32_t)tl->vt->GetTypeInfoOfGuid(tl, &IID_IInterop, (void**)&ti), 8);
  if (ti) {
    check_info(ti, 3);
    BSTR_ n = 0, d = 0;
    emit("com_ti_doc_type", 0, (uint32_t)ti->vt->GetDocumentation(ti, -1, &n, &d, 0, 0), 8);
    emit("com_ti_doc_name", 0, bhash(n), 16);
    emit("com_ti_doc_doc", 0, bhash(d), 16);
    SysFreeString(n);
    SysFreeString(d);
    n = 0;
    emit("com_ti_doc_member", 0, (uint32_t)ti->vt->GetDocumentation(ti, 2, &n, 0, 0, 0), 8);
    emit("com_ti_doc_member_name", 0, bhash(n), 16);
    SysFreeString(n);
    BSTR_ names[4] = {0, 0, 0, 0};
    uint32_t cnt = 99;
    emit("com_ti_names", 0, (uint32_t)ti->vt->GetNames(ti, 1, names, 4, &cnt) | (uint64_t)cnt << 32, 16);
    emit("com_ti_names_text", 0, bhash(names[0]) ^ bhash(names[1]) * 3 ^ bhash(names[2]) * 5 ^
                                     bhash(names[3]) * 7, 16);
    for (int i = 0; i < 4; i++) SysFreeString(names[i]), names[i] = 0;
    emit("com_ti_names_max2", 0, (uint32_t)ti->vt->GetNames(ti, 1, names, 2, &cnt) | (uint64_t)cnt << 32, 16);
    for (int i = 0; i < 2; i++) SysFreeString(names[i]);
    emit("com_ti_names_bad", 0, (uint32_t)ti->vt->GetNames(ti, 99, names, 4, &cnt), 8);
    ITypeLib_* owner = 0;
    uint32_t idx = 99;
    emit("com_ti_container", 0, (uint32_t)ti->vt->GetContainingTypeLib(ti, (void**)&owner, &idx) |
                                    (uint64_t)idx << 32, 16);
    if (owner) {
      emit("com_ti_container_count", 0, owner->vt->GetTypeInfoCount(owner), 8);
      owner->vt->Release(owner);
    }
    void* u = 0;
    emit("com_ti_qi", 0, (uint32_t)ti->vt->QueryInterface(ti, &IID_IUnknown_, &u), 8);
    emit("com_ti_qi_same", 0, u == (void*)ti, 1);
    ti->vt->Release(ti);
    if (u) ((ITypeInfo_*)u)->vt->Release(u);
  }
  ITypeInfo_* co = 0;
  emit("com_tl_coclass", 0, (uint32_t)tl->vt->GetTypeInfo(tl, 1, (void**)&co), 8);
  if (co) {
    check_info(co, 5);
    co->vt->Release(co);
  }

  BSTR_ path = 0;
  char want[260];
  GetModuleFileNameA(isrv, want, sizeof want);
  uint32_t n = 0;
  while (want[n]) n++;
  want[n - 3] = 't', want[n - 2] = 'l', want[n - 1] = 'b';
  emit("com_tl_query_path", 0, (uint32_t)QueryPathOfRegTypeLib(&LIBID_Interop, 1, 0, 0, &path), 8);
  int match = path != 0 && SysStringLen(path) == n;
  for (uint32_t i = 0; match && i < n; i++) match = path[i] == (WCHAR_)(uint8_t)want[i];
  emit("com_tl_query_path_match", 0, match, 1);
  SysFreeString(path);

  run_funcdesc(tl);
  tl->vt->Release(tl);
  void* bad = (void*)0xdeadbeef;
  emit("com_tl_unknown_libid", 0, (uint32_t)LoadRegTypeLib(&IID_IUnrelated, 1, 0, 0, &bad), 8);
  emit("com_tl_unknown_out", 0, bad == 0, 1);
  emit("com_tl_other_major", 0, (uint32_t)LoadRegTypeLib(&LIBID_Interop, 2, 0, 0, &bad), 8);
  emit("com_tl_newer_minor", 0, (uint32_t)LoadRegTypeLib(&LIBID_Interop, 1, 5, 0, &bad), 8);
  emit("com_tl_lcid_us", 0, (uint32_t)LoadRegTypeLib(&LIBID_Interop, 1, 0, 0x409, &bad), 8);
  if (!bad) bad = (void*)0;
  emit("com_tl_missing_file", 0, (uint32_t)LoadTypeLib((const WCHAR_*)L"nofile_interop.tlb", &bad), 8);

  // The registry entries RegisterTypeLib wrote.
  char key[160];
  uint32_t k = iface_key(key);
  emit("com_tl_reg_interface", 0, reg_default(key), 16);
  const char tail[] = "\\TypeLib";
  for (int i = 0; tail[i]; i++) key[k++] = tail[i];
  key[k] = 0;
  emit("com_tl_reg_interface_typelib", 0, reg_default(key), 16);
  k -= 8;
  const char ps[] = "\\ProxyStubClsid32";
  for (int i = 0; ps[i]; i++) key[k++] = ps[i];
  key[k] = 0;
  emit("com_tl_reg_interface_proxystub", 0, reg_default(key), 16);
  (void)kLibid;
}

// After DllUnregisterServer: the library and its interface are gone.
void run_typelib_unregistered(void) {
  void* tl = (void*)0xdeadbeef;
  emit("com_tl_after_unreg", 0, (uint32_t)LoadRegTypeLib(&LIBID_Interop, 1, 0, 0, &tl), 8);
  char key[160];
  iface_key(key);
  emit("com_tl_reg_interface_gone", 0, reg_default(key), 16);
}
