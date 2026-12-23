// GUIDs and the IInterop vtable shared by the COM fixture server (isrv.c)
// and the test executable (grp_com.c). All identifiers are original.
#ifndef COM_IDS_H_
#define COM_IDS_H_
#include "../recomp_fixtures/rt.h"

typedef struct { uint32_t d1; uint16_t d2, d3; uint8_t d4[8]; } GUID_;
typedef uint16_t WCHAR_;
typedef WCHAR_* BSTR_;
typedef struct {
  uint16_t vt, r1, r2, r3;
  union { int32_t l; double d; BSTR_ b; void* p; int64_t ll; } u;
} VARIANT_;

#define GUID_DEF(name, a, b, c, d0, d1, d2, d3, d4, d5, d6, d7) \
  static const GUID_ name = {a, b, c, {d0, d1, d2, d3, d4, d5, d6, d7}}
GUID_DEF(IID_IUnknown_, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46);
GUID_DEF(IID_IClassFactory_, 1, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46);
GUID_DEF(CLSID_Interop, 0x7A3B1C20, 0x5D4E, 0x4F60, 0x8A, 0x91, 0x0B, 0x2C, 0x3D, 0x4E, 0x5F, 0x60);
GUID_DEF(IID_IInterop, 0x7A3B1C21, 0x5D4E, 0x4F60, 0x8A, 0x91, 0x0B, 0x2C, 0x3D, 0x4E, 0x5F, 0x60);
GUID_DEF(LIBID_Interop, 0x7A3B1C22, 0x5D4E, 0x4F60, 0x8A, 0x91, 0x0B, 0x2C, 0x3D, 0x4E, 0x5F, 0x60);
GUID_DEF(IID_IUnrelated, 0x7A3B1C2F, 0x5D4E, 0x4F60, 0x8A, 0x91, 0x0B, 0x2C, 0x3D, 0x4E, 0x5F, 0x60);

typedef struct IInterop IInterop;
// IUnknown (3 methods) then the interface's own.
typedef struct {
  int32_t (WINAPI_* QueryInterface)(void*, const GUID_*, void**);
  uint32_t (WINAPI_* AddRef)(void*);
  uint32_t (WINAPI_* Release)(void*);
  int32_t (WINAPI_* Add)(void*, int32_t, int32_t, int32_t*);
  int32_t (WINAPI_* Echo)(void*, BSTR_, BSTR_*);
  int32_t (WINAPI_* GetVariant)(void*, VARIANT_*);
  int32_t (WINAPI_* Counter)(void*, int32_t*);
} IInteropVtbl;
struct IInterop { const IInteropVtbl* vt; };

typedef struct {
  int32_t (WINAPI_* QueryInterface)(void*, const GUID_*, void**);
  uint32_t (WINAPI_* AddRef)(void*);
  uint32_t (WINAPI_* Release)(void*);
  int32_t (WINAPI_* CreateInstance)(void*, void*, const GUID_*, void**);
  int32_t (WINAPI_* LockServer)(void*, int32_t);
} IClassFactoryVtbl;
typedef struct { const IClassFactoryVtbl* vt; } IClassFactory_;

// ITypeLib (13 methods) and ITypeInfo (22): the slots the fixture calls.
typedef struct {
  int32_t (WINAPI_* QueryInterface)(void*, const GUID_*, void**);
  uint32_t (WINAPI_* AddRef)(void*);
  uint32_t (WINAPI_* Release)(void*);
  uint32_t (WINAPI_* GetTypeInfoCount)(void*);
  int32_t (WINAPI_* GetTypeInfo)(void*, uint32_t, void**);
  int32_t (WINAPI_* GetTypeInfoType)(void*, uint32_t, int32_t*);
  int32_t (WINAPI_* GetTypeInfoOfGuid)(void*, const GUID_*, void**);
  int32_t (WINAPI_* GetLibAttr)(void*, uint8_t**);
  void* GetTypeComp;
  int32_t (WINAPI_* GetDocumentation)(void*, int32_t, BSTR_*, BSTR_*, uint32_t*, BSTR_*);
  void* IsName;
  void* FindName;
  void (WINAPI_* ReleaseTLibAttr)(void*, uint8_t*);
} ITypeLibVtbl;
typedef struct {
  int32_t (WINAPI_* QueryInterface)(void*, const GUID_*, void**);
  uint32_t (WINAPI_* AddRef)(void*);
  uint32_t (WINAPI_* Release)(void*);
  int32_t (WINAPI_* GetTypeAttr)(void*, uint8_t**);
  void* GetTypeComp;
  int32_t (WINAPI_* GetFuncDesc)(void*, uint32_t, void**);
  void* GetVarDesc;
  int32_t (WINAPI_* GetNames)(void*, int32_t, BSTR_*, uint32_t, uint32_t*);
  void* GetRefTypeOfImplType, *GetImplTypeFlags, *GetIDsOfNames, *Invoke;
  int32_t (WINAPI_* GetDocumentation)(void*, int32_t, BSTR_*, BSTR_*, uint32_t*, BSTR_*);
  void* GetDllEntry, *GetRefTypeInfo, *AddressOfMember, *CreateInstance, *GetMOPS;
  int32_t (WINAPI_* GetContainingTypeLib)(void*, void**, uint32_t*);
  void (WINAPI_* ReleaseTypeAttr)(void*, uint8_t*);
  void (WINAPI_* ReleaseFuncDesc)(void*, void*);
  void* ReleaseVarDesc;
} ITypeInfoVtbl;
typedef struct { const ITypeLibVtbl* vt; } ITypeLib_;
typedef struct { const ITypeInfoVtbl* vt; } ITypeInfo_;

#define PROGID_INTEROP "Interop.Server.1"
#endif  // COM_IDS_H_
