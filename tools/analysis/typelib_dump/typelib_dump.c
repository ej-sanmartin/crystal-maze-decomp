// Dumps the metadata of a COM type library (embedded in a DLL, or a .tlb)
// as tab-separated records, using only the documented ITypeLib/ITypeInfo
// API. It reads the file; it does not modify it or register anything.
//
// Records (first field is the record kind):
//   LIB   guid  name  major.minor
//   TYPE  name  guid  kind  cFuncs cVars cImplTypes  cbVft  flags
//   IMPL  type  implemented-type  implflags
//   FUNC  type  name  memid  invkind  callconv  oVft  cParams  returns
//   PARAM type  func  index  name  flags  type-text
//   VAR   type  name  memid  type-text  [const value]
//
// Usage: typelib_dump.exe <path-to-dll-or-tlb>
// Build (32-bit):
//   zig cc -target x86-windows-gnu typelib_dump.c -o typelib_dump.exe \
//       -lole32 -loleaut32 -luuid

#define COBJMACROS
#include <windows.h>
#include <oleauto.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Converts a wide string to UTF-8 in a static ring of buffers.
static const char* U8(const wchar_t* w) {
  static char ring[8][512];
  static int idx;
  char* out = ring[idx++ & 7];
  if (!w) return "";
  if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, out, 512, NULL, NULL)) out[0] = 0;
  return out;
}

// Formats a GUID as {XXXXXXXX-...} into a static ring of buffers.
static const char* GuidText(const GUID* g) {
  static char ring[8][48];
  static int idx;
  char* out = ring[idx++ & 7];
  sprintf(out, "{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
          g->Data1, g->Data2, g->Data3, g->Data4[0], g->Data4[1],
          g->Data4[2], g->Data4[3], g->Data4[4], g->Data4[5], g->Data4[6],
          g->Data4[7]);
  return out;
}

static const char* VtName(VARTYPE vt) {
  switch (vt) {
    case VT_EMPTY: return "empty";    case VT_NULL: return "null";
    case VT_I2: return "short";       case VT_I4: return "long";
    case VT_R4: return "float";       case VT_R8: return "double";
    case VT_CY: return "currency";    case VT_DATE: return "DATE";
    case VT_BSTR: return "BSTR";      case VT_DISPATCH: return "IDispatch*";
    case VT_ERROR: return "SCODE";    case VT_BOOL: return "VARIANT_BOOL";
    case VT_VARIANT: return "VARIANT"; case VT_UNKNOWN: return "IUnknown*";
    case VT_I1: return "char";        case VT_UI1: return "unsigned char";
    case VT_UI2: return "unsigned short"; case VT_UI4: return "unsigned long";
    case VT_I8: return "int64";       case VT_UI8: return "uint64";
    case VT_INT: return "int";        case VT_UINT: return "unsigned int";
    case VT_VOID: return "void";      case VT_HRESULT: return "HRESULT";
    case VT_LPSTR: return "LPSTR";    case VT_LPWSTR: return "LPWSTR";
    default: return NULL;
  }
}

// Writes a readable type for `td` into `out` (size n), resolving typedefs.
static void TypeText(ITypeInfo* ti, const TYPEDESC* td, char* out, size_t n) {
  const char* base = VtName(td->vt);
  if (td->vt == VT_PTR) {
    char inner[200];
    TypeText(ti, td->lptdesc, inner, sizeof inner);
    snprintf(out, n, "%s*", inner);
  } else if (td->vt == VT_SAFEARRAY) {
    char inner[200];
    TypeText(ti, td->lptdesc, inner, sizeof inner);
    snprintf(out, n, "SAFEARRAY(%s)", inner);
  } else if (td->vt == VT_CARRAY) {
    char inner[200];
    TypeText(ti, &td->lpadesc->tdescElem, inner, sizeof inner);
    snprintf(out, n, "%s[%lu]", inner, td->lpadesc->rgbounds[0].cElements);
  } else if (td->vt == VT_USERDEFINED) {
    ITypeInfo* ref = NULL;
    BSTR name = NULL;
    if (SUCCEEDED(ITypeInfo_GetRefTypeInfo(ti, td->hreftype, &ref))) {
      ITypeInfo_GetDocumentation(ref, MEMBERID_NIL, &name, NULL, NULL, NULL);
      snprintf(out, n, "%s", U8(name));
      SysFreeString(name);
      ITypeInfo_Release(ref);
    } else {
      snprintf(out, n, "userdefined(0x%lx)", (unsigned long)td->hreftype);
    }
  } else if (base) {
    snprintf(out, n, "%s", base);
  } else {
    snprintf(out, n, "vt%u", (unsigned)td->vt);
  }
}

static const char* KindName(TYPEKIND k) {
  static const char* names[] = {"enum", "record", "module", "interface",
                                "dispatch", "coclass", "alias", "union"};
  return k < 8 ? names[k] : "?";
}

// Dumps every function and variable of one type.
static void DumpMembers(ITypeInfo* ti, const char* tname,
                        const TYPEATTR* ta) {
  for (UINT i = 0; i < ta->cFuncs; i++) {
    FUNCDESC* fd = NULL;
    if (FAILED(ITypeInfo_GetFuncDesc(ti, i, &fd))) continue;
    BSTR names[32];
    UINT got = 0;
    ITypeInfo_GetNames(ti, fd->memid, names, 32, &got);
    char ret[200];
    TypeText(ti, &fd->elemdescFunc.tdesc, ret, sizeof ret);
    printf("FUNC\t%s\t%s\t%ld\t%d\t%d\t%d\t%d\t%s\n", tname,
           got ? U8(names[0]) : "?", fd->memid, fd->invkind, fd->callconv,
           fd->oVft, fd->cParams, ret);
    for (SHORT p = 0; p < fd->cParams; p++) {
      char pt[200];
      TypeText(ti, &fd->lprgelemdescParam[p].tdesc, pt, sizeof pt);
      printf("PARAM\t%s\t%s\t%d\t%s\t0x%x\t%s\n", tname,
             got ? U8(names[0]) : "?", p,
             (UINT)(p + 1) < got ? U8(names[p + 1]) : "",
             fd->lprgelemdescParam[p].paramdesc.wParamFlags, pt);
    }
    for (UINT k = 0; k < got; k++) SysFreeString(names[k]);
    ITypeInfo_ReleaseFuncDesc(ti, fd);
  }
  for (UINT i = 0; i < ta->cVars; i++) {
    VARDESC* vd = NULL;
    if (FAILED(ITypeInfo_GetVarDesc(ti, i, &vd))) continue;
    BSTR name = NULL;
    UINT got = 0;
    ITypeInfo_GetNames(ti, vd->memid, &name, 1, &got);
    char vt[200];
    TypeText(ti, &vd->elemdescVar.tdesc, vt, sizeof vt);
    printf("VAR\t%s\t%s\t%ld\t%s", tname, got ? U8(name) : "?", vd->memid, vt);
    if (vd->varkind == VAR_CONST && vd->lpvarValue->vt == VT_I4)
      printf("\t%ld", vd->lpvarValue->lVal);
    printf("\n");
    if (got) SysFreeString(name);
    ITypeInfo_ReleaseVarDesc(ti, vd);
  }
}

// Entry point; see the usage comment at the top of the file.
int main(int argc, char** argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: typelib_dump <dll-or-tlb>\n");
    return 1;
  }
  wchar_t path[MAX_PATH];
  MultiByteToWideChar(CP_UTF8, 0, argv[1], -1, path, MAX_PATH);
  ITypeLib* lib = NULL;
  HRESULT hr = LoadTypeLibEx(path, REGKIND_NONE, &lib);
  if (FAILED(hr)) {
    fprintf(stderr, "LoadTypeLibEx failed: 0x%08lx\n", (unsigned long)hr);
    return 2;
  }
  TLIBATTR* la = NULL;
  BSTR lname = NULL;
  ITypeLib_GetLibAttr(lib, &la);
  ITypeLib_GetDocumentation(lib, -1, &lname, NULL, NULL, NULL);
  printf("LIB\t%s\t%s\t%u.%u\n", GuidText(&la->guid), U8(lname),
         la->wMajorVerNum, la->wMinorVerNum);
  ITypeLib_ReleaseTLibAttr(lib, la);
  for (UINT i = 0; i < ITypeLib_GetTypeInfoCount(lib); i++) {
    ITypeInfo* ti = NULL;
    TYPEATTR* ta = NULL;
    BSTR name = NULL;
    ITypeLib_GetTypeInfo(lib, i, &ti);
    ITypeInfo_GetTypeAttr(ti, &ta);
    ITypeInfo_GetDocumentation(ti, MEMBERID_NIL, &name, NULL, NULL, NULL);
    char tname[256];
    snprintf(tname, sizeof tname, "%s", U8(name));
    printf("TYPE\t%s\t%s\t%s\t%u\t%u\t%u\t%u\t0x%x\n", tname,
           GuidText(&ta->guid), KindName(ta->typekind), ta->cFuncs,
           ta->cVars, ta->cImplTypes, ta->cbSizeVft, ta->wTypeFlags);
    for (UINT k = 0; k < ta->cImplTypes; k++) {
      HREFTYPE ref;
      ITypeInfo* it = NULL;
      BSTR iname = NULL;
      int flags = 0;
      ITypeInfo_GetRefTypeOfImplType(ti, k, &ref);
      ITypeInfo_GetImplTypeFlags(ti, k, &flags);
      if (SUCCEEDED(ITypeInfo_GetRefTypeInfo(ti, ref, &it))) {
        ITypeInfo_GetDocumentation(it, MEMBERID_NIL, &iname, NULL, NULL, NULL);
        printf("IMPL\t%s\t%s\t0x%x\n", tname, U8(iname), flags);
        SysFreeString(iname);
        ITypeInfo_Release(it);
      }
    }
    DumpMembers(ti, tname, ta);
    ITypeInfo_ReleaseTypeAttr(ti, ta);
    ITypeInfo_Release(ti);
    SysFreeString(name);
  }
  ITypeLib_Release(lib);
  return 0;
}
