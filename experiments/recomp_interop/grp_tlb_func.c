// Fixture group "com", function descriptions: GetTypeAttr and GetFuncDesc of
// a vtable interface, a dual interface's dispatch view and a dispinterface,
// as ATL's name cache, Invoke and event sinks read them. Records are diffed against Wine's. Original.
#include "com_ids.h"

#define IMPORT __declspec(dllimport)
IMPORT uint32_t WINAPI_ SysStringLen(BSTR_);
IMPORT void WINAPI_ SysFreeString(BSTR_);

static const GUID_ kIidDual = {0x7A3B1C23, 0x5D4E, 0x4F60,
                               {0x8A, 0x91, 0x0B, 0x2C, 0x3D, 0x4E, 0x5F, 0x60}};
static const GUID_ kIidEvents = {0x7A3B1C24, 0x5D4E, 0x4F60,
                                 {0x8A, 0x91, 0x0B, 0x2C,
                                  0x3D, 0x4E, 0x5F, 0x60}};

// The FUNCDESC fields of a 32-bit guest (documented oaidl.h layout).
typedef struct {
  const uint8_t* tdesc;  // pointee of VT_PTR, or a referenced type
  uint16_t vt, pad;
  uint32_t ptr;
  uint16_t flags, pad2;
} ElemDesc;

typedef struct {
  int32_t memid;
  void* scodes;
  ElemDesc* params;
  uint32_t funckind, invkind, callconv;
  int16_t nparams, nopt, vft, nscodes;
  ElemDesc result;
  uint16_t flags;
} FuncDesc;

// The type and its chain of pointees, one byte per level.
static uint64_t types(const uint8_t* tdesc, uint16_t vt) {
  uint64_t v = 0;
  for (int i = 0; i < 4; i++) {
    v = v << 8 | (vt & 0xff);
    if (vt != 26 || !tdesc) break;  // VT_PTR
    vt = *(const uint16_t*)(tdesc + 4);
    tdesc = *(const uint8_t* const*)tdesc;
  }
  return v;
}

static void describe(ITypeInfo_* ti, uint32_t tag, uint32_t index) {
  const uint64_t id = tag << 8 | index;
  FuncDesc* f = 0;
  emit("com_fd_hr", id, (uint32_t)ti->vt->GetFuncDesc(ti, index, (void**)&f), 8);
  if (!f) return;
  emit("com_fd_memid", id, (uint32_t)f->memid, 8);
  emit("com_fd_kind", id,
       f->funckind | f->invkind << 8 | f->callconv << 16 |
           (uint64_t)f->flags << 32, 16);
  emit("com_fd_shape", id,
       (uint16_t)f->nparams | (uint32_t)(uint16_t)f->nopt << 16 |
           (uint64_t)(uint16_t)f->vft << 32 |
           (uint64_t)(uint16_t)f->nscodes << 48, 16);
  emit("com_fd_result", id, types(f->result.tdesc, f->result.vt), 16);
  for (int p = 0; p < f->nparams && p < 8; p++)
    emit("com_fd_param", id << 8 | p,
         types(f->params[p].tdesc, f->params[p].vt) |
             (uint64_t)f->params[p].flags << 32, 16);
  BSTR_ name = 0;
  emit("com_fd_name_hr", id,
       (uint32_t)ti->vt->GetDocumentation(ti, f->memid, &name, 0, 0, 0), 8);
  emit("com_fd_name", id, name ? fnv(name, SysStringLen(name) * 2) : 0, 16);
  SysFreeString(name);
  BSTR_ names[10];
  uint32_t count = 0;
  ti->vt->GetNames(ti, f->memid, names, 10, &count);
  emit("com_fd_names", id, count, 8);
  for (uint32_t i = 0; i < count; i++) SysFreeString(names[i]);
  ti->vt->ReleaseFuncDesc(ti, f);
}

static void interface(ITypeLib_* tl, const GUID_* iid, uint32_t tag) {
  ITypeInfo_* ti = 0;
  emit("com_fd_info", tag,
       (uint32_t)tl->vt->GetTypeInfoOfGuid(tl, iid, (void**)&ti), 8);
  if (!ti) return;
  uint8_t* a = 0;
  ti->vt->GetTypeAttr(ti, &a);
  if (!a) return;
  const uint32_t n = *(const uint16_t*)(a + 44);
  emit("com_fd_attr", tag,
       n | (uint64_t)*(const uint16_t*)(a + 48) << 16 |
           (uint64_t)*(const uint16_t*)(a + 50) << 32 |
           (uint64_t)*(const uint32_t*)(a + 40) << 48, 16);
  emit("com_fd_attr_flags", tag, *(const uint16_t*)(a + 54), 8);
  ti->vt->ReleaseTypeAttr(ti, a);
  for (uint32_t i = 0; i < n && i < 16; i++) describe(ti, tag, i);
  describe(ti, tag, n);  // out of range
  ti->vt->Release(ti);
}

void run_funcdesc(ITypeLib_* tl) {
  interface(tl, &IID_IInterop, 1);
  interface(tl, &kIidDual, 2);
  interface(tl, &kIidEvents, 3);
}
