# Compatibility census and gap priorities (x86recomp)

Aggregate results of `tools/recomp/census.py` and `census_priority.py`
(sprint 2, phases 2 and 3). Full machine-readable output is
`local/census/{census,priority}.json` plus `census.md` and `priority.md`
(gitignored: derived from the game). Tags: **[C]** measured, **[P]**
probable, **[U]** unknown. Re-run with `compat_report.py --refresh`.

## Native run of the real application (Sprint 5) [C]

`tools/native/cmr_game.py` lifts `Maze.exe`, seven engine DLLs and Wine's
`msvcp60.dll` and `atl.dll`, links them into one arm64 binary and runs it
until the first failure. Only this run shows what the application does
natively.

| State | Evidence from the run |
| --- | --- |
| Statically imported | PE tables of the ten images |
| Resolved during loading | all ten mapped; no unresolved lifted-to-lifted import was reported |
| Dynamically requested | the Wine DLLs ask `GetProcAddress` for `ntdll` debug helpers and `_set_new_handler` |
| Actually invoked | handlers in `kernel32`, `msvcrt`, `ucrtbase`, `ole32`, `user32`, `ntdll` |
| Implemented | the invoked handlers, except the next row |
| Partial or constant | `__getmainargs` (partial); `__set_app_type`, `__iob_func`, `DisableThreadLibraryCalls` |
| Unsupported, optional | the `GetProcAddress` names: NULL, tolerated |
| Demonstrated blocker | `shell32!SHGetSpecialFolderPathA`, called by `webdriver.dll` (returns to `6702cfed`) |
| Unknown | every import not reached before the blocker |

The stop is inside the construction of the game's ActiveX control:
`WinMain` `00402370` → `CreateWindowExA` → window procedure `004039a0` →
`00401e60` → `atl.dll!AtlAxCreateControl` → `CoCreateInstance` →
`webdriver.dll`. One window exists and was never shown; no graphics or audio
device was created. `wtap.dll` was not loaded on the way.

Gaps passed, in order: `user32!GetClassInfoExA` and Unicode window
procedures (patch 0044), a class named by atom (0045), ATL's run-time
window-procedure thunk (0046).

Static survey of the control (PE imports without a handler, lifted engine
DLLs excluded; how many are actually called is unknown [U]): `gdi32` 23,
`user32` 19, `kernel32` 15, `wininet` 9, `ole32` 9, `msvcrt` 6, `ws2_32` 5,
`oleaut32` 4, `shell32` 2, `advapi32` 1.

A missing function import is not itself a failure: it is fatal only when
called, between lifted modules too (patch 0018, fixture `fail_ghost`). A
missing data import is reported as `data.import_access`. The static tables
below say nothing about which names the game calls.

## Method

- Inputs: Ghidra exports (function ranges), PE tables (named, ordinal,
  delay imports and forwarded exports), the `recomp_lift` report per image
  (generated source discarded, nothing executed), a source scan of the
  x86recomp HLE (`hle_registry.py`), and the earlier Wine trace and load
  order. Instruction families come from capstone over function ranges.
- Status per imported name: `implemented`, `partial`, `stub`, `declared`
  (named, no handler: fatal when called), `alias-candidate` (an HLE module
  with the same function under another DLL name, e.g. msvcrt to
  ucrtbase), `name missing`, `DLL unmodelled`, `internal` (provided by an
  archive module). **A stub or partial entry is never counted as support.**
  The status comes from a source heuristic, not from behaviour.
- Observed vs inferred: kernel32, user32 and msvcrt calls are not in the
  trace (`+relay` is excluded), so "not observed" means unknown, never
  "unreachable". Priorities: P0 process init (statically imported before
  `ddraw` loads), P1 graphics/middleware init, P2 seen during normal play,
  P3 string-only (dynamic) evidence, P4 no evidence of runtime use (modules
  never seen loaded: `SaveFileDLL`, `GDF`, `wtap`, `msvcp71`, `msvcr71`).

## Lifter coverage [C]

All nine analysed images lift: 149 to 4643 functions each, 7.2k to 174k
instructions. Unimplemented sites: `Maze.exe` has 2 (one `aas`, one
undecodable byte run at `00454455`); the other eight images have none.
Indirect control flow is plentiful (e.g. `Maze.exe` 1705 indirect calls, 19
jump tables); how many resolve at run time is [U].

Instruction families (static): x87 sites `Maze.exe` 5732, `wdengine.dll`
21068; MMX `Maze.exe` 580, `wdengine.dll` 1; SSE only in `wdengine.dll`
(71). Exception handling [C]: `__CxxFrameHandler` and `_CxxThrowException`
in five images (235 FuncInfo magics in `Maze.exe`), `_except_handler3`,
`_setjmp3`, `RtlUnwind` in `SaveFileDLL`.

## Imports (distinct names over all images)

216 implemented, 15 partial, 46 stub, 39 alias candidates, 231 name
missing, 164 in unmodelled DLLs, 1123 internal (cross-archive).
Unmodelled DLLs: msvcp60, wininet, shlwapi, msacm32, avifil32, atl,
iphlpapi (dinput is modelled since patch 0024). Name-missing hot spots,
Sprint 4 end: kernel32 73 (plus 24 stubs), winmm 37, gdi32 27, user32 22,
advapi32 17, ole32 11, ddraw 7, shell32 9, oleaut32 6, ws2_32 5, msvcrt 9.
msvcrt went from 119 names without a handler to 15 (9 missing, 3 partial,
3 stub: `type_info` dtor, `terminate`, `_purecall`, `_tempnam`,
`_beginthread`, `raise`, `_setjmp3`, ...).

Sprint 4 deltas (baseline diff): HLE entries implemented 972 to 1172,
game imports verified by a fixture 22 to 50, regfix 3727 to 4314 records,
interop suite (new) 390 records, synth 126 to 198, stage0/offscreen 38 to
90. 160 gaps resolved or changed, 20 new or changed.

Priority table (unique names): P0 398 (151 missing, 163 in unmodelled DLLs,
39 alias, 10 partial, 35 stub), P1 24, P2 12, P3 13, P4 95.

## Highest-impact gaps (ranked by priority, impact and effort)

1. **32-bit C++ exception handling [C], closed for the fixtures in
   Sprint 3** (patch 0013; gaps in `docs/OPEN_QUESTIONS.md`). Five images use
   `__CxxFrameHandler`/`_CxxThrowException`; not yet run on a real image.
2. **msvcp60 ABI.** 52 names, 934 call sites, no HLE; MSVC6 STL mangled
   names. A lifted Wine `msvcp60.dll` answers them in the game diagnostic
   (`docs/MSVCP60.md`). msvcrt is now mostly covered.
3. **Win32 breadth** (kernel32, user32, advapi32, gdi32, winmm, oleaut32,
   ole32): many small P0 names; unknown how many are on the live path.
4. **Legacy DirectDraw v1 interfaces and `IDirectDrawClipper`** [C]: seen
   thousands of times in the trace (`IDirectDrawSurface::Blt` 2451,
   `IDirectDrawClipper::GetClipList` 2740). `IDirectDrawClipper` itself is
   implemented since Sprint 3 (patch 0016); the v1 interfaces are implemented since patch 0021). `TestCooperativeLevel` (11971
   calls) and `IDirect3DVertexBuffer7::Unlock` (7314) are stubs; DirectSound
   `Lock` is partial (4671).
5. **Out of scope by rule:** `wtap.dll` (protection layer, documented not
   analysed) and the `WLD3.*` payloads.

Dependency structure [C]: `webdriver.dll` imports from `wdengine`,
`objectbundle`, `actorobject`; those import from `wdengine`; no
unresolved cross-module imports. `dx7drv.dll` carries its own D3D7 driver
path, so whether the HLE `ddraw` or the engine's DLL is used is [U].

Per-module numbers change when the HLE changes; use the baseline diff
(`compat_report.py`), not this text, for trends.
