// Writes isrv.tlb next to this executable: the type library of the COM
// fixture server (LIBID_Interop, IInterop : IUnknown with four methods,
// coclass Interop). Run once under Wine (regress.py --refresh), which has a
// type-library writer; the native runtime only reads the file. Original.
#define COBJMACROS
#include <windows.h>
#include <oaidl.h>

static const GUID kLibid = {0x7A3B1C22, 0x5D4E, 0x4F60, {0x8A, 0x91, 0x0B, 0x2C, 0x3D, 0x4E, 0x5F, 0x60}};
static const GUID kIid = {0x7A3B1C21, 0x5D4E, 0x4F60, {0x8A, 0x91, 0x0B, 0x2C, 0x3D, 0x4E, 0x5F, 0x60}};
static const GUID kClsid = {0x7A3B1C20, 0x5D4E, 0x4F60, {0x8A, 0x91, 0x0B, 0x2C, 0x3D, 0x4E, 0x5F, 0x60}};
static const GUID kStdOle = {0x00020430, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID kITypeInfo = {0x00020401, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID kIUnknown = {0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

static ELEMDESC g_params[4][3];
static TYPEDESC g_ptr[4][3];
static TYPEDESC g_pointee[4][3];

// Adds method `id` (vtable slot 3 + id - 1) returning HRESULT with the
// given parameter types ((VT_PTR to) vt, in/out flags).
static void add_method(ICreateTypeInfo* ti, int id, const wchar_t* name, int n,
                       const VARTYPE* vt, const USHORT* flags, const wchar_t** pnames) {
  FUNCDESC fd;
  char* z = (char*)&fd;
  for (unsigned i = 0; i < sizeof fd; i++) z[i] = 0;
  fd.memid = id;
  fd.funckind = FUNC_PUREVIRTUAL;
  fd.invkind = INVOKE_FUNC;
  fd.callconv = CC_STDCALL;
  fd.cParams = (SHORT)n;
  fd.oVft = (SHORT)(4 * (2 + id));
  fd.elemdescFunc.tdesc.vt = VT_HRESULT;
  fd.lprgelemdescParam = g_params[id - 1];
  for (int i = 0; i < n; i++) {
    ELEMDESC* e = &g_params[id - 1][i];
    e->paramdesc.wParamFlags = flags[i];
    if (flags[i] & PARAMFLAG_FOUT) {  // [out] T*: a pointer to the type
      g_pointee[id - 1][i].vt = vt[i];
      g_ptr[id - 1][i].vt = VT_PTR;
      g_ptr[id - 1][i].lptdesc = &g_pointee[id - 1][i];
      e->tdesc = g_ptr[id - 1][i];
    } else {
      e->tdesc.vt = vt[i];
    }
  }
  ICreateTypeInfo_AddFuncDesc(ti, id - 1, &fd);
  const wchar_t* names[4];
  names[0] = name;
  for (int i = 0; i < n; i++) names[1 + i] = pnames[i];
  ICreateTypeInfo_SetFuncAndParamNames(ti, id - 1, (LPOLESTR*)names, (UINT)(n + 1));
}

int main_(const char* out) {
  wchar_t wpath[MAX_PATH];
  MultiByteToWideChar(CP_ACP, 0, out, -1, wpath, MAX_PATH);
  ICreateTypeLib2* lib = 0;
  if (CreateTypeLib2(SYS_WIN32, wpath, &lib)) return 2;
  ICreateTypeLib2_SetGuid(lib, &kLibid);
  ICreateTypeLib2_SetName(lib, L"InteropLib");
  ICreateTypeLib2_SetVersion(lib, 1, 0);
  ICreateTypeLib2_SetDocString(lib, L"Interop fixture type library");

  ITypeLib* stdole = 0;
  ITypeInfo* iunknown = 0;
  if (LoadRegTypeLib(&kStdOle, 2, 0, 0, &stdole) ||
      ITypeLib_GetTypeInfoOfGuid(stdole, &kIUnknown, &iunknown))
    return 3;

  ICreateTypeInfo* iface = 0;
  ICreateTypeLib2_CreateTypeInfo(lib, L"IInterop", TKIND_INTERFACE, &iface);
  ICreateTypeInfo_SetGuid(iface, &kIid);
  ICreateTypeInfo_SetVersion(iface, 1, 0);
  ICreateTypeInfo_SetTypeFlags(iface, 0x100);  // TYPEFLAG_FOLEAUTOMATION
  ICreateTypeInfo_SetDocString(iface, L"The fixture interface");
  HREFTYPE href;
  ICreateTypeInfo_AddRefTypeInfo(iface, iunknown, &href);
  ICreateTypeInfo_AddImplType(iface, 0, href);

  const wchar_t* add_n[] = {L"a", L"b", L"sum"};
  const VARTYPE add_t[] = {VT_I4, VT_I4, VT_I4};
  const USHORT add_f[] = {PARAMFLAG_FIN, PARAMFLAG_FIN, PARAMFLAG_FOUT};
  add_method(iface, 1, L"Add", 3, add_t, add_f, add_n);
  const wchar_t* echo_n[] = {L"text", L"result"};
  const VARTYPE echo_t[] = {VT_BSTR, VT_BSTR};
  const USHORT echo_f[] = {PARAMFLAG_FIN, PARAMFLAG_FOUT};
  add_method(iface, 2, L"Echo", 2, echo_t, echo_f, echo_n);
  const wchar_t* var_n[] = {L"value"};
  const VARTYPE var_t[] = {VT_VARIANT};
  const USHORT var_f[] = {PARAMFLAG_FOUT};
  add_method(iface, 3, L"GetVariant", 1, var_t, var_f, var_n);
  const wchar_t* cnt_n[] = {L"calls"};
  const VARTYPE cnt_t[] = {VT_I4};
  const USHORT cnt_f[] = {PARAMFLAG_FOUT};
  add_method(iface, 4, L"Counter", 1, cnt_t, cnt_f, cnt_n);

  ICreateTypeInfo* coclass = 0;
  ICreateTypeLib2_CreateTypeInfo(lib, L"Interop", TKIND_COCLASS, &coclass);
  ICreateTypeInfo_SetGuid(coclass, &kClsid);
  ICreateTypeInfo_SetVersion(coclass, 1, 0);
  ITypeInfo* iface_ti = 0;
  ICreateTypeInfo_QueryInterface(iface, &kITypeInfo, (void**)&iface_ti);
  ICreateTypeInfo_AddRefTypeInfo(coclass, iface_ti, &href);
  ICreateTypeInfo_AddImplType(coclass, 0, href);
  ICreateTypeInfo_SetImplTypeFlags(coclass, 0, IMPLTYPEFLAG_FDEFAULT);
  return ICreateTypeLib2_SaveAllChanges(lib) ? 4 : 0;
}

int tlbgen_start(void) {
  char path[MAX_PATH];
  CoInitialize(0);
  DWORD n = GetModuleFileNameA(0, path, MAX_PATH);
  while (n && path[n - 1] != '\\') n--;
  const char* name = "isrv.tlb";
  for (int i = 0; name[i]; i++) path[n + i] = name[i];
  path[n + 8] = 0;
  ExitProcess((UINT)main_(path));
  return 0;
}
