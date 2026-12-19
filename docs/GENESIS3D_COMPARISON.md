# Genesis3D comparison

How the engine DLL (`wdengine.dll`) relates to the public Genesis3D
source. Tags: **[C]** measured here, **[P]** probable, **[U]** unknown.
Nothing was decompiled in bulk; every number comes from the tools below.
A matching name is never taken as matching behavior.

## Inputs

- Public tree: `RealityFactory/Genesis3D` (git `f85b288`), cloned into
  `local/third_party/Genesis3D` (gitignored). Its README says it is "based
  on Genesis3D Version 1.1 released November 15, 1999, by WildTangent" with
  later community changes (file headers carry edits to 2004,
  `GE_VERSION_MINOR` 3). It is **not** the original WildTangent drop [C].
- Binaries: `wdengine.dll` and the other WebDriver DLLs from the user's
  install; Ghidra exports under `local/analysis/ghidra_export`.

## Tools (all reproducible, no game bytes in the repo)

| Tool | What it does |
|---|---|
| `tools/binary_inspection/msvc_names.py` | Decodes MSVC C (`@f@N`) and C++ (`?...`) export names to convention, scope, return and parameter types, stack-argument bytes. |
| `tools/analysis/g3d_headers.py` | Parses `GENESISAPI` prototypes from public headers (626) with stack-argument sizes. |
| `tools/analysis/g3d_compare.py` | Classifies each name (`match`, `abi-changed`, `public-only`, `export-only`), measures import usage per DLL, and compares embedded source paths and string literals. |
| `tools/analysis/pe_call_emu.py` | Calls one function of a PE32 image in a CPU emulator (cdecl/stdcall/fastcall/thiscall, x87 returns, buffers, `fs:[0]`, msvcrt math stubs). |
| `tools/analysis/g3d_diff_test.py` | Runs the public C (clang, native) and the DLL's export (emulated) on the same deterministic inputs and compares results. |

Validation of the tools:

- Decoder vs Ghidra: names were cross-checked against Ghidra's own
  demangling; this found a scope-order bug (`Foo::Bar` decoded as
  `Bar::Foo`), now fixed with a regression test [C].
- Emulator vs independently written fixtures (`experiments/lift_fixtures`,
  `tests/test_native_research.py`): cdecl, stdcall, fastcall, 64-bit and
  x87 returns, vtable dispatch and the `fs:[0]` chain are exercised.
  Passing tests mean the calls are set up correctly, not that every
  instruction is emulated correctly [P].

## 1. Interface matching (symbol and signature)

`wdengine.dll` has 1,829 exports: 950 fastcall C (`@name@N`, N = argument
bytes), 1 stdcall, 8 plain C, 839 MSVC C++ (774 member functions with a
decoded class scope), 16 vftables and 15 data. Against the 626 public
prototypes [C]:

| Class | Count | Meaning |
|---|---:|---|
| `match` | 152 | same name, same calling convention, same stack bytes |
| `abi-changed` | 10 | same name, different stack bytes |
| `public-only` | 464 | in public headers, not exported |
| `export-only` | 797 | exported, not in public headers (C++ classes, extensions) |

Matches by header module: Math 86, VFile 25, Bitmap 16, Support 13,
Camera 11, World 1. Public-only is dominated by Actor (152), Physics
(91), Bitmap (81), sprite (30) and World (25). Where the Actor and Physics
APIs went (another DLL, C++ classes, or removed) is [U] and not tested.

The 10 ABI-changed functions (binary vs public argument bytes):
`geCamera_TransformArray` 24/16, `geCamera_TransformAndProjectArray`
24/16, `geXForm3d_TransformArray` 24/16, `geEngine_DrawBitmap` 24/20,
`geEngine_SetDriverAndMode` 28/12, `geEngine_SetFogEnable` 20/28,
`geErrorLog_Report` 16/12, `geTClip_SetTexture` 12/4,
`geTClip_SetupEdges` 36/24, `geTClip_Triangle` 8/4 [C]. The only public
function with inline assembly is `geXForm3d_TransformArray`, and the
binary carries a `Math\asmxform3d` path [P]; no explanation was found for
the other nine changes [U]. The convention check is against the headers,
so an extra or reordered parameter is detected but not distinguished from
a changed type.

Who uses what (imports of `wdengine.dll` by the other DLLs) [C]:

| Importer | Total | Public-match | Public ABI-changed | Engine-only |
|---|---:|---:|---:|---:|
| `webdriver.dll` | 492 | 58 | 2 | 432 |
| `actorobject.dll` | 251 | 42 | 0 | 209 |
| `ObjectBundle.dll` | 375 | 36 | 1 | 338 |
| `Sound.dll` | 64 | 8 | 0 | 56 |
| `dx7drv.dll` | 33 | 9 | 0 | 24 |

So 73-90% of the `wdengine.dll` symbols each middleware DLL imports are
**not** in the public API (88% for `webdriver.dll`). A public-header
Genesis3D drop-in cannot satisfy the game's DLLs [C].
The engine-only side is largely C++ (774 member exports; top classes:
`MaterialRes` 129, `BitmapRes` 94, `geObject` 78, `geResource` 68,
`Collision` 47, `geShadowProjector` 42, `LightObj` 38).

## 2. Behavioral comparison (Math module, 86 matched functions)

Only pure-math functions with value or buffer arguments were testable
(86 of the 152 matches). Nothing in Bitmap, VFile, Support or Camera has
been run [U]. Public C and the DLL were run on 40 deterministic random trials each
(`g3d_diff_test.py`). For `const` struct inputs the generator produces the
documented preconditions (valid box, unit quaternion, orthonormal
transform). Float results use a scaled absolute tolerance of 2e-5; ulp
counts are not used because near-cancelling sums differ by hundreds of
ulp between x87 and float32 for the same formula.

| Public layout | Result |
|---|---|
| as published (`geVec3d` 12 bytes, `geXForm3d` 48 bytes) | 24 identical, 17 close, 2 pad-lane, **43 different** |
| hypothesis `padded4` (below) | 52 identical, 23 close, 10 pad-lane, **1 different** |

Hypothesis `padded4`, built by patching copies of the public headers.
Evidence is behavioral (the public code reproduces the DLL's outputs only
with this layout); individual instructions were not audited [C for
behavior, P for the exact layout]:

- `geVec3d` is 16 bytes (`X,Y,Z` plus a pad). `geVec3d_CrossProduct`
  (`6624dee0`) is reported `pad-lane`: it writes word 3 in 40/40 trials.
- `geXForm3d` rows are 4 floats wide (diagonal at words 0, 5, 10;
  translation at words 12-14; 64 bytes).
- `geExtBox` is therefore 32 bytes (`Min` at 0, `Max` at 16).
- `geQuaternion` is unchanged (`W,X,Y,Z`).

Meaning of the statuses: `identical` bit-for-bit on all trials; `close`
within tolerance (x87 53-bit intermediates vs float32); `pad-lane` only
the padding dword differs (the DLL writes it, the public code leaves it).

The one real divergence is `geXForm3d_Orthonormalize` (`6624f580`): all
nine rotation words differ in 40/40 trials on non-orthogonal input [C].
The binary orders the Gram-Schmidt steps differently (Z first, from
disassembly [P]). The DLL also exports `geXForm3d_Orthonormalize_PreserveZ`
(`6624f310`), which the public headers do not declare [C]. Whether the two
agree on already-orthogonal input was not tested [U]. A same-name function
can be a different algorithm.

## 3. Lineage and licensing

- Build paths in `wdengine.dll` are `C:\Projects\LocalWebDriver\
  Genesis20\Source\...` [C]. A bundled string reads "Software driver.
  v200.4. Copyright 1998-1999, Eclipse Entertainment" [C]. The engine is
  a WildTangent-modified Genesis3D lineage ("Genesis20") [P].
- Embedded source paths vs the public tree [C]: `Support/log.c`,
  `Support/mempool.c`, `VFile/vfile.c` same path; `Bitmap/bitmap.cpp` and
  `Engine/engine.cpp` same stem but C became C++; `Support/list.c` moved;
  `lza.c`, `span.c` (SoftDrv2), `cpu.cpp`, `geResourceFactory.cpp`,
  `geUserPoly.cpp`, `vipm.cpp` do not exist publicly. Only 1 of 395
  public string literals appears in the binary.
- Public license: Genesis3D Public License 1.01
  (`local/third_party/Genesis3D/g3dlicense.txt`). It is source-available
  with a share-alike clause for modified source and a logo requirement.
  The original WildTangent/Eclipse terms for the binaries in this archive
  were not found [U]. This repository does not copy public Genesis3D code
  or game code, so the license is not triggered by the tools above, which
  only read both sides. Any future reimplementation that copies public code
  would need review [P, not legal advice].

## 4. What is understood

| Middleware responsibility | Understanding |
|---|---|
| Math, VFile, parts of Bitmap/Camera/Support | Public behavior, with changed struct layout (padded) [C for Math] |
| Engine/driver glue, resource classes (`MaterialRes`, `BitmapRes`) | Names and sizes only; no public counterpart [U] |
| Physics, collision (`Collision`, `SweptHull`) | Exported C++ classes, not compared [U] |
| Software rasterizer pieces | `span.c` embedded, public SoftDrv2 differs [U] |
| Rendering path actually used at run time | Direct3D 7 via `dx7drv` (`docs/RUNTIME_OBSERVATIONS.md`) [C] |

## Reproduce

```sh
local/venv/bin/python tools/analysis/g3d_compare.py \
  local/third_party/Genesis3D "local/original/Crystal Maze/WebDriver"
UC_IGNORE_REG_BREAK=1 local/venv/bin/python \
  tools/analysis/g3d_diff_test.py local/third_party/Genesis3D \
  "local/original/Crystal Maze/WebDriver/wdengine.dll" --layout padded4
```

The emulator needs JIT memory, so run it outside the agent sandbox.
Outputs: `local/analysis/g3d_compare/{summary.json,classification.tsv,
diff_public.tsv,diff_padded4.tsv}`.
