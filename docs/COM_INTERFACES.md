# COM interfaces of the WebDriver control

Metadata recovered from the control's own type library, and how far it
gets us. Tags: **[C]** measured, **[P]** probable, **[U]** unknown.

## Source and tools

| Tool | Purpose |
|---|---|
| `tools/analysis/typelib_dump/typelib_dump.c` | Walks `ITypeLib`/`ITypeInfo` through the real COM API and writes `LIB/TYPE/IMPL/FUNC/PARAM/VAR` TSV rows. Built with zig (`x86-windows-gnu`) to `local/tools/typelib_dump.exe`, run under Wine with the type library registered. |
| `tools/analysis/typelib_report.py` | Searches binaries for each interface/coclass GUID (COM byte order), reports which binary references which IID, writes `IID_<name>` address labels and a vtable-slot table. |
| `tools/analysis/wine_run.py` | Runs a helper `.exe` through the existing Wine setup. |

Outputs (gitignored): `local/analysis/typelib/webdriver.tsv`,
`iid_labels_maze.tsv`, `vtable_slots.tsv`. Method names, IIDs and
signatures come from the type library the vendor shipped, not from
decompilation; that is why no per-function manual work was needed.

## What the type library contains [C]

Library `WT3DLib` 1.0, LIBID `{FA13AA2E-CA9B-11D2-9780-00104B242EA3}`.
75 types, 2,158 functions:

| Kind | Count | Notes |
|---|---:|---|
| dispatch-kind interfaces | 31 | 30 `IWT*` interfaces with vtable offsets (dual), plus the outgoing `_IWTEvents` dispinterface |
| plain interfaces | 2 | `IWTNS` (4 methods), `IWTContainerNS` (1 method); `IUnknown`-derived |
| coclass | 1 | `WT` = `{FA13A9FA-CA9B-11D2-9780-00104B242EA3}` |
| enums | 41 | e.g. `EventType`, `ObjectType`, `LightType` |

Largest interfaces by method count: `IWTActor` 151, `IWTShadow` 137,
`IWTAudioClip3D` 135, `IWTString3D` 128, `IWTSpout` 126, `IWTPortal` 125,
`IWTCamera` 123, `IWTLight` 122.

### Calling convention and return values

- 2,156 of 2,158 functions are declared `CC_STDCALL` [C]. Vtable slots
  start at byte 28 (`IDispatch` is 7 slots) and the 30 interfaces use 144
  distinct offsets up to 600 [C]. `this` is the first stack argument.
- Only the outgoing `_IWTEvents` methods return `HRESULT`. The control's
  methods are declared to return the value directly: `void` 1,316, `int`
  186, `long` 154, `BSTR` 93, `IWTVector3D*` 75, `IWTObject*` 67,
  `unsigned long` 60, `VARIANT` 39, `float` 38, and others [C for the
  metadata].
- Consequence for an ABI implementation [P]: `float` results come back in
  `ST0`, 16-byte `VARIANT` results through a hidden return pointer, and
  there is no `[out, retval]` argument. A native reimplementation of the
  interface, or an ABI test, must cover x87 returns; this is the same
  mechanism tested in `experiments/lift_fixtures` (`f3_retfloat`). The
  declared return type was not verified against disassembly of a
  `float`-returning call site [U].

## Who references which interface [C]

IIDs found in each image (`typelib_report.py`); this is evidence of a
reference (QueryInterface, ATL smart pointer), not of calls:

| Image | IIDs referenced (of 34 GUID-bearing types) |
|---|---|
| `webdriver.dll` | all 34 |
| `Maze.exe` (unpacked) | 18: `IWT`, `IWTActor`, `IWTBitmap`, `IWTCamera`, `IWTCollisionInfo`, `IWTContainer`, `IWTDrop`, `IWTEvent`, `IWTFile`, `IWTGroup`, `IWTKeyboardPollInfo`, `IWTLight`, `IWTModel`, `IWTObject`, `IWTStage`, `IWTSurfaceShader`, `IWTVector3D`, `_IWTEvents` |
| `wdengine.dll` | 0 |

- `wdengine.dll` embeds no IID, so it is COM-free: all COM lives in
  `webdriver.dll`, which wraps the engine through its 492 imported
  `wdengine` symbols (`docs/GENESIS3D_COMPARISON.md`) [C].
- Not referenced by the game exe (so unused by it, unless obtained from
  another interface [U]): audio (`IWTAudioClip`, `IWTAudioClip3D`),
  `IWTFont`, `IWTJoystick`, `IWTMousePollInfo`, `IWTPortal`,
  `IWTShadow`, `IWTSpout`, `IWTString3D`, `IWTSysInfo`,
  `IWTVisualizer`, `IWTOrientation3D`, `IWTOnLoadEvent`, `IWTNS`,
  `IWTContainerNS`.
- Consequence: a native replacement that covers only these 18 interfaces
  (and `WT` itself) is enough for this one game's exe. Method-level use is
  [U].

## What the type library does not give us

The vtable slot of a `call [reg+disp]` site is known from the type
library, but the *interface* is not. Measured on the unpacked `Maze.exe`
`.text` by linear disassembly (`call dword ptr [reg+disp]`, base not
`esp`/`ebp`): 373 sites, 54 distinct displacements; 161 sites land on a
typelib slot offset; for those sites the median number of candidate
interfaces is 18 (max 30) and **no site has a unique candidate** [C]. The
30 interfaces overlap almost completely in offsets, so displacement alone
cannot type a call site. Binding needs data flow: which `QueryInterface`
IID or factory call produced the pointer (a typed pointer propagation
pass, not implemented) [U]. This also means `call [reg+disp]` counts in
other docs (1,208 sites incl. all bases) are not interface-resolved.

## Executable and middleware relationships [C unless noted]

```
Maze.exe (ATL host, 18 IIDs)
   |  CoCreateInstance {FA13A9FA...}  (registered coclass + typelib)
   v
webdriver.dll (all COM, 34 IIDs; imports 492 wdengine symbols)
   |-- wdengine.dll   engine, 1,829 exports, no COM
   |-- actorobject.dll, ObjectBundle.dll, Sound.dll  (plug-ins; import 251,
   |      375 and 64 wdengine symbols; load order in RUNTIME_OBSERVATIONS)
   '-- dx7drv.dll     D3D7 renderer (dx5drv loaded but unused) [C, runtime]
```

## Ghidra integration

`iid_labels_maze.tsv` (117 address/label rows for `Maze.exe`) is the
input for labeling IID data. Applying the labels to the Ghidra project was
not done; no script exists yet [U]. The Ghidra export (`ExportDecompile.java`) now
also emits `// GLOBAL` lines (address, type, access width) for globals a
function touches, which is the basis for typing data when lifting
(`docs/LIFTING_EXPERIMENTS.md`).

## Reproduce

```sh
# typelib must be registered: python3 tools/launch/cmr_launch.py register
python3 tools/analysis/wine_run.py local/tools/typelib_dump.exe \
  --out local/analysis/typelib/webdriver.tsv
python3 tools/analysis/typelib_report.py \
  local/analysis/typelib/webdriver.tsv local/analysis/unpacked/Maze_unpacked.exe \
  "local/original/Crystal Maze/WebDriver/webdriver.dll" \
  --labels local/analysis/typelib/iid_labels_maze.tsv \
  --slots local/analysis/typelib/vtable_slots.tsv
```

## Runtime activation (Sprint 4)

The lifted runtime now activates coclasses from the registry the way the
control is created on Windows: `CoCreateInstance` reads
`CLSID\{...}\InprocServer32`, loads the (lifted) DLL, calls
`DllGetClassObject` and `IClassFactory::CreateInstance` (patch 0019, 114
Wine-exact `com_*` records). `LoadTypeLib`, `RegisterTypeLib` and
`ITypeInfo` walking work on real `.tlb` files (patch 0020, 57 records), so a
registered `webdriver` type library resolves as under Wine. Hidden `VARIANT`
return pointers and float-in-`ST0` returns remain inferred [P]; the game's
control itself was not instantiated in that work. The later native run of the
game reaches its construction without loading `wtap.dll` and stops there (see
`docs/COMPAT_CENSUS.md`) [C]; whether later stages need `wtap.dll` is [U].
