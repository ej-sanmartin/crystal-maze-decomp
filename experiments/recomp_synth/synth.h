// Interfaces shared by the synthetic app's executable and its two DLLs
// (synth_geo.dll, synth_io.dll). Original code; no Windows headers so it
// can be included next to rt.h.
#ifndef SYNTH_H_
#define SYNTH_H_
#include <stdint.h>

#define SC __attribute__((stdcall))

typedef struct { uint32_t d1; uint16_t d2, d3; uint8_t d4[8]; } SGUID;
// Same layout as D3DTLVERTEX (pre-transformed, pre-lit).
typedef struct {
  float x, y, z, rhw;
  uint32_t color, specular;
  float tu, tv;
} SVertex;

// COM-style objects: vtable pointer first, AddRef/Release counting.
typedef struct IMesh IMesh;
typedef struct {
  int32_t (SC* QueryInterface)(IMesh*, const SGUID*, void**);
  uint32_t (SC* AddRef)(IMesh*);
  uint32_t (SC* Release)(IMesh*);
  uint32_t (SC* GetVertexCount)(IMesh*);
  // Writes up to `cap` vertices of the mesh centred on (cx, cy), scaled and
  // rotated by `deg` degrees; returns the count.
  uint32_t (SC* Fill)(IMesh*, SVertex*, uint32_t cap, float cx, float cy,
                      float scale, float deg);
} IMeshVtbl;
struct IMesh { const IMeshVtbl* v; uint32_t refs, kind; };

typedef struct IMeshFactory IMeshFactory;
typedef struct {
  int32_t (SC* QueryInterface)(IMeshFactory*, const SGUID*, void**);
  uint32_t (SC* AddRef)(IMeshFactory*);
  uint32_t (SC* Release)(IMeshFactory*);
  int32_t (SC* CreateMesh)(IMeshFactory*, uint32_t kind, IMesh**);
} IMeshFactoryVtbl;
struct IMeshFactory { const IMeshFactoryVtbl* v; uint32_t refs; };

// {5b1d0001-0000-4000-8000-00c0ffee0001} and ...0002.
#define SYNTH_IID_FACTORY {0x5b1d0001, 0, 0x4000, {0x80, 0, 0, 0xc0, 0xff, 0xee, 0, 1}}
#define SYNTH_IID_MESH {0x5b1d0002, 0, 0x4000, {0x80, 0, 0, 0xc0, 0xff, 0xee, 0, 2}}
#define S_OK_ 0
#define E_NOINTERFACE_ ((int32_t)0x80004002)

typedef struct {
  uint32_t width, height, volume;
  char name[16];
} SynthConfig;
typedef void (SC* line_cb)(const char* line, void* user);

#define SYNTH_EXC_CODE 0xE0535931u  // raised by synth_io.dll
#endif  // SYNTH_H_
