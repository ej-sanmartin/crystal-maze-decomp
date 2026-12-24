# Architecture (static analysis only)

Nothing here was observed at run time. Ghidra 12.2 output is an imperfect
reconstruction; addresses are virtual addresses in the analyzed images
(`Maze_unpacked.exe` base `0x400000`; each DLL at its own preferred base).
Confidence: **[C]** confirmed by direct, repeated evidence, **[P]** probable,
**[U]** unknown. Function names `FUN_xxxxxxxx` are Ghidra defaults; role names
below are our labels, not recovered originals.

## One-paragraph model

`Maze.exe` is a small C++ (VC6, ATL 3.0 era) host program. It creates a
top-level window, hosts the WildTangent **WebDriver** as an ActiveX/COM
control inside an `AtlAxWin` child, checks the driver version and display
capabilities, and then runs the game's logic (screens, levels, scoring,
settings) against the driver's COM interfaces. Rendering, scene graph, asset
loading, input and most timing live in the WebDriver DLLs
(`webdriver.dll` + `wdengine.dll` + plugin DLLs), a Genesis3D-derived engine.
`Maze.exe` additionally statically contains its own audio library for music
and effects. [P overall; each piece below carries its own tag.]

## 1. Initialization of `Maze.exe`

| Step | Address | Evidence | Tag |
|---|---|---|---|
| PE entry | `0x455cba` | MSVC CRT startup: SEH frame, `__set_app_type(2)`, `__p__fmode`, `_adjust_fdiv`, `initterm` x2, `__getmainargs`, command-line skip loop, `GetStartupInfoA`, `GetModuleHandleA`, then `exit(FUN_00402370(hInst, 0, cmdline))` | C |
| WinMain-equivalent | `0x402370` | Receives `(HINSTANCE, 0, char*)`; builds `std::string` of the command line; `CoInitialize`; message loop at the end; `CoUninitialize` | C |
| ATL module setup | `0x4030d0`, `0x4032f0` | Struct at `0x472520` with `cbSize=0x84` and version word `0x300` (matches ATL 3.0 module struct shape); `0x4030d0` calls `InitializeCriticalSection` | P |
| ATL imports | `atl.dll` ordinals 39, 42, 47 via thunks `0x4303f0`, `0x4303f6`, `0x4303fc` | Import by ordinal only; names not recovered (ATL 3.0 `atl.dll` exports by ordinal) | C that ordinals are used; U on names |
| Window class | `0x403bd0` | `GetClassInfoExA`/`RegisterClassExA` with format `ATL:%8.8X` (ATL window-class naming idiom) | P |
| Window creation | `0x403aa0` | `CreateWindowExA` wrapper. Called from `0x402370` with style `0x6cf0000`, then `SetWindowLongA(GWL_STYLE, 0xca0000)`, `SetWindowTextA("Crystal Maze")`, icon `0xc9`, `ShowWindow(10)` | C |
| Host class | `0x402370` | Window class name pointer set to `AtlAxWin` (string `0x463448`): ATL's ActiveX host window | C |
| Control creation | `0x401e60` (called from `0x403e35`) | Calls `0x403b50` which calls ATL ordinal 47 thunk; GUID `{BDB9B021-CAFF-11D2-9780-00104B242EA3}` at `0x463070`; wide string `{FA13A9FA-CA9B-11D2-9780-00104B242EA3}` at `0x4633dc`. Both GUIDs also appear as binary constants in `webdriver.dll` (offsets `0x5e648`, `0x5e818`) and `webdriver.dll` strings carry `CLSID:FA13A9FA-...` | C that Maze creates a WT control; P that FA13A9FA is the CLSID and BDB9B021 the queried interface |
| Failure paths | `0x401e60` | "The WildTangent Web Driver cannot be found on your system" (`0x463350`) and download URL `http://www.wildtangent.com/download/`; `0x401d70`/`0x401cd0` open a browser/launch via registry `shell\open\command` and `CreateProcessA` | C |
| Version gate | `0x401e60` | Compares driver against version string `3.0.0.0` (`0x463348`); "Web Driver version is out of date" | P |
| Capability checks | `0x401e60` | Four COM vtable calls at offset `+0xa0`, mapped to four messages: DirectX too old, unsupported color depth (needs 16-bit or better), 24-bit warning, no 3D acceleration; fatal ones `MessageBoxA` + `DestroyWindow` | P |
| Game init | `0x401020` -> `0x404080` | `0x401020` references `"3.2.0.7"` and calls `0x404080`, which loads `media/levels.wtxt`, `media/font/font.wpg`, `media/font/font_a.wpg`, `.//media//font//font.dat`, and calls settings (`0x404820`), online/DRM init (`0x42c820`, out of scope) | P |

The overall initialization shape (CRT -> `WinMain` -> ATL host -> control
creation -> game init) is **confirmed**. The interface identity of the WT
control and the exact vtable slots are not.

## 2. What the WildTangent runtime appears to own

All **[C]** unless tagged; evidence is exports, import lists and embedded
source paths.

* `webdriver.dll` (712,704 bytes): the COM server. Exports
  `DllGetClassObject`, `DllCanUnloadNow`, `DllRegisterServer`, plus
  `CWT_WindowProc`, `CWT_SetFilesPath`, `CWT_StopDownloads`, `IWT2CWT`.
  Source paths `WebDriver20\WebDriver\Source\WebDriver.cpp`, `WT\WT.cpp`,
  `Font\WTFont.cpp`, `Portal\WTPortal.cpp`, `Model\WTModelPatch.cpp`,
  `Support\Reader.cpp`. Owns: DirectInput (`DirectInputCreateA` at
  `0x6704ca58`), networking/downloads (`wininet`, `ws2_32`), registry/
  `WTDebug.ini` config, version negotiation, display-mode checks, window
  messages (`SetTimer`, `PeekMessageA`, `SendMessageTimeoutA`), the content
  file reader (`0x6702d3ec`, see FILE_FORMATS.md), and plugin loading.
* `wdengine.dll` (720,896 bytes): the engine core. Source paths
  `Genesis20\Source\Engine\engine.cpp`, `Bitmap\bitmap.cpp`,
  `Bitmap\Compression\lza.c`, `VFile\vfile.c`, `Support\{list,log,mempool,cpu}.c`,
  `geResourceFactory.cpp`, `geWorld\geUserPoly.cpp`, `vipm.cpp` (view-
  independent progressive meshes), `Engine\Drivers\SoftDrv2\span.c`
  (software rasterizer). Exports 1,727 symbols, mostly demangled C++ classes:
  `geObject`, `geResource`, `geResourceMgr`, `geResourceIndex`, `BitmapRes`,
  `MaterialRes`, `LightObj`, `LightmapRes`, `geProjector`,
  `geShadowProjector`, `geUVMap*` reflection/refraction mappers,
  `CCollisionManager`, `Collision::*`, `Ray`, `Plane`, `SweptHull`,
  `WTTimer`, `WTTicker`, `WTMutex`, `WTProfiler`. Contains zlib
  (`inflate 1.1.3`), JPEG and PNG readers (`BitmapRes::ReadFromPNG`).
  The naming (`ge*`, `geVFile`, `geEngine_*`, `SoftDrv2`) and the driver
  copyright "Eclipse Entertainment" indicate a **Genesis3D-derived** engine
  [P: strong naming evidence, source lineage not proven].
* Plugin DLLs register resource classes with the engine through
  `geResourceFactory_RegisterClass` (52 call sites in `webdriver.dll`):
  `actorobject.dll` (`ActorObject`, `BoneObject`, `geGeometryRes`,
  `geMotionRes`, `ActorAnimationControl`, 288 exports), `ObjectBundle.dll`
  (`CameraObject`, `ModelObject`, `PortalObject`, `TriMeshObject`,
  `SpoutObject`, `ProceduralShifter`/`Fire`/`ElectricFX`/`AVI`,
  `geString3d`/`geGlyph3d` text, 385 exports), `Sound.dll` (audio system,
  `__CreateAudioSystem`, `createVisObj`, 8 exports).
* Video drivers `dx5drv.dll` and `dx7drv.dll` each export only `DriverHook`
  and carry "D3D DX5/DX7 driver. v200.4. Copyright 1999, Eclipse
  Entertainment". `wdengine.dll` lists "DirectX 5/6/7/8" and "Software
  (DDraw-based)" driver names and loads `dx5drv`/`dx6drv`/`dx7drv`/`dx8drv`
  by name; `webdriver.dll` strings also name `dx8drv.dll`. Only dx5 and dx7
  are shipped [C].

Maze-side usage of the engine: the game exe references asset files by
relative path (`media/...`) and kind: `.wsad` (actor/scene description),
`.wpg`/`.wjp` (images), `.ogg`/`.wav` (audio), and drives named objects
("Title", "quit button", "Character", "Powerup", "Platform", "Decoration",
"Light", "Reaper", "animation", "shifter ..." procedural-texture parameter
strings) [P]. How each call crosses the COM boundary is **not recovered** (U).

## 3. Windows APIs and external libraries

See DEPENDENCIES.md for full lists. Highlights:

* `Maze.exe`: kernel32, user32, advapi32 (registry), ole32/oleaut32 (COM,
  BSTR via ordinals 2/6/7/8/9/146/162/200), shell32 (`ShellExecuteExA`),
  winmm, msacm32, `msvcp60.dll` (std::string/locale), `msvcrt.dll`, `atl.dll`.
  Dynamic: `ddraw.dll`, `dsound.dll` (`0x45c0cc`..`0x45c12c`, used by the
  audio library, `LoadLibraryA` at `0x441623`).
* Runtime DLLs add: `ddraw`, `dinput`, `wininet`, `ws2_32`, `avifil32`,
  `gdi32`, `shlwapi`, `version`.

## 4. Memory management

* Heap: C runtime `malloc/free/realloc/calloc` from `msvcrt.dll` in every
  module (e.g. `Maze.exe` 41/43/3 call sites; `wdengine.dll` 22/34/4/2);
  C++ `operator new` (`0x455a90`, thunk to CRT) and `std::basic_string`
  (`_Grow`, `_Tidy`, `_Eos` seen in `0x402370`) [C].
* Engine pool/list helpers: `Genesis20\Source\Support\mempool.c`,
  `list.c` [P: path strings only; usage not traced].
* COM/BSTR (`SysAllocString`/`SysFreeString` via oleaut32 ordinals) at
  `0x401990`, `0x403880`, `0x429dd0` and ~20 more sites; `CoTaskMemAlloc`
  in the plugin DLLs [C].
* Reference counting: heavy use of `InterlockedIncrement`/`Decrement`
  (48 call sites for decrement in `Maze.exe`, 105 increment in `webdriver.dll`):
  COM-style `AddRef/Release` [C]. A shared release helper is `0x41d750`
  (535 callers, 13 bytes) [P].
* No custom allocator/arena inside `Maze.exe`; resource lifetime is managed by
  the engine's `geResource`/`geResourceMgr` (load state, priority,
  `LockRes/UnlockRes`, `WaitTilLoaded`, `AddLoadCompleteNotification`
  exports in `Sound.dll` and `wdengine.dll`) [C that these APIs exist; U on how
  Maze uses them].

## 5. Rendering and audio technologies

Rendering [C]: DirectDraw + Direct3D through driver DLLs (DX5 and DX7 shipped;
engine also supports DX6/DX8 and a software DDraw path). `dx7drv.dll`
imports `DirectDrawEnumerateA`, resolves `DirectDrawCreateEx` /
`DirectDrawEnumerateExA` dynamically; D3D is reached via COM from DirectDraw
(no `d3d*.dll` import). Engine C API exposes `geEngine_GetD3DDevice7`,
`geEngine_GetDirectDraw7`, `geEngine_SetDriverAndModeWidthHeight`,
`geEngine_TestDriverAndModeWidthHeight`. Fixed-function pipeline era; no
shader files exist in the archive [P: absence of evidence].

Audio, two stacks [C]:
1. **Inside `Maze.exe`** (`0x430000`..`0x455000`): a statically linked
   sound library whose embedded source paths are
   `C:\source\projects\wdretro\Prototype\wdr_snd\3.60\src\*.c`
   (`fsound.c`, `fsound_sample.c`, `fsound_stream.c`, `sound_software.c`,
   `output_winmm.c`, `output_asio.cpp`, `format_wav.c`, `format_oggvorbis.c`,
   `format_it.c`, `format_aiff.c`, `format_mpeg.c`, `mixer_fpui.c`) and
   bundled Ogg Vorbis sources (`vorbis\lib\*.c`, `ogg\src\*.c`). Mixer-quality
   names `WDR_MIXER_QUALITY_*` (C, FPU, MMXP5, MMXP6). The file layout and
   `fsound` naming match the FMOD 3.x lineage [P: naming only]. Back ends:
   waveOut (`0x437400` region), DirectSound (`dsound.dll`, `DirectSoundCreate`
   family), ASIO (registry `software\asio`, `0x44103b`/`0x441246`); ACM
   (`msacm32`) for format conversion.
2. **WebDriver `Sound.dll`**: `DirectSound`, `msacm32`, `winmm` (`midiStream*`),
   exports `__CreateAudioSystem`, `IsWaveFormatSupported`, `createVisObj`.

The game's music is `.ogg` and effects are `.wav` loaded by path from the
exe (`0x4097c0` music selection by theme; `0x40c030`, `0x4251c0` effects) [P].

## 6. Update and render cycle

The game-side per-frame entry is identified (below); what delivers it is not.

* `Maze.exe` has a plain `GetMessage`/`DispatchMessage` loop (`0x402370`),
  not a polling `PeekMessage` game loop, and its only timing calls
  (`timeGetTime`, `QueryPerformanceCounter` at `0x4397a1`) sit inside the
  statically linked audio library, not in game code [C].
* The engine owns the clock: `WTTimer` (`0x66253aea`: `timeBeginPeriod`,
  `CreateEventA`; `timeSetEvent` at `0x66253b73`), `WTTicker`
  (`0x66253821`: `QueryPerformanceCounter/Frequency`), worker threads
  (`_beginthread` at `0x66253117`), and `webdriver.dll` `SetTimer`
  (`0x670185a0`) and `PeekMessageA` (`0x67017844`) [C].
* Therefore the update/render cycle is most probably **driven by the
  WebDriver/engine through COM callbacks into game objects** [P]. The
  engine-to-game delivery path remains **unidentified (U)**.
* **Game object (`FUN_0040e3f0`, ctor; created in `0x401020`).** A node of an
  intrusive doubly linked list (`prev +4`, `next +8`, head
  `_DAT_004724ec`, append `0x41ab80`) [C]. Fields: `+0x10` countdown timer
  in ms, `+0x14` state, `+0x20..+0x4c` current screen objects, `+0x54` pause
  object (`0x40af90`), `+0x58` = 700, `+0x60` flag [C]. Base ctor
  `0x41a820` (vtable `0x45b6d0`), game vtable `0x45b518`: slot 1 `0x41aaf0`
  Reset (`state=-1`, `timer=0`), slot 2 `0x40e580` event(id), slot 3
  `0x40e820` key(code, down), slot 5 `0x40ec20` **update(dt_ms)** [C by code;
  slot roles P]. Slots 2/3/5 were not auto-created by Ghidra;
  `ExportDecompile.java` now creates them in memory.
* **update(dt)** first runs the pause object (`0x40b660`) and a countdown
  `0x41aab0(this, dt)` (subtract, true when `<= 0`) [C]. If true it switches
  on the state [C]. Transitions (screen ctor in parentheses, role [P]):
  `0` init (engine call at `[DAT_004724f8]+0xe4`, `srand(time)`) -> `0x65`
  intro (`0x40d0c0`, 4000 ms) -> `0x66` logo/loading (`0x40fe50`) -> `0x67`
  -> title (`0x41acb0`) in state `100`. From `100`, events 6/7/8/9/10 go to
  `0x72` best scores (`0x416940`), `0x75` options (`0x419740`), `0x77` help
  (`0x4151e0`), `0x79`, `0x7b` (-> `0x7c`, `0x410b70`). Event 3 -> `0x71`,
  5 -> `0x66`, 2 -> `0x6a` -> `0x6b` level select (`0x40f700`), `0x6e/0x6f`
  start level (`0x412da0`) -> `0x70` in level, `0x74` name entry
  (`0x4171c0`), `0x7e` ending (`0x412070`). Keys: Esc `0x1b`, `F` `0x46`,
  `H` `0x48` (help, only in state `0x70`) and others [P].
* **Frame delivery path** [C by code, roles P]: control event pump
  `webdriver.dll 6701391d` -> ATL sink `0x401a60` (DISPID `0x13ec`) ->
  `0x4015e0` -> tick `0x4046f0` -> manager `0x41ac50` -> slot 5 `0x40ec20`.
  The events are described by the type library embedded in `webdriver.dll`
  (`_IWTEvents`); if it is not registered (Wine), COM cannot marshal them,
  `update` never runs and only the engine's own mesh plus quad is drawn
  (black window). After registering it, `media/intro`, `media/ui` and
  `media/audio` load and the game plays [C, user-observed].
* Game "screens" are separate large functions keyed by UI text: pause
  `0x40af90`, level complete `0x40d8a0`, level select `0x40f700`, intro
  `0x40d0c0`, ending/credits `0x412070`, tutorial/help `0x4151e0`, best scores
  `0x416940`, name entry `0x4171c0`, options `0x419740`, title `0x41acb0`,
  quit prompt `0x41a290` [P: by referenced strings].

## 7. Subsystem boundaries

| Subsystem | Location | Boundary evidence | Tag |
|---|---|---|---|
| CRT/startup | `0x455cba`..`0x4561xx` | Standard CRT code | C |
| ATL host glue | `0x402370`..`0x403e40`, `0x4303f0`..`0x430400` | ATL idioms, ordinals | P |
| Game logic and UI | `0x404080`..`0x42f600` | Game strings, asset paths, `std::string` use | P |
| Online/leaderboard/DRM client | `0x42c820`..`0x430070` | `games.wildtangent.com`, leaderboard URL, `DRM3_Function*` (see below) | C that it exists; out of scope |
| Audio library | `0x430070`..`0x44a000` | `wdr_snd` source paths | C |
| Ogg Vorbis | `0x44a670`..`0x455290` | `vorbis\lib\*.c` paths | C |
| Engine/driver | `WebDriver\*.dll` | Separate DLLs; COM and exported C++ API | C |

By function bytes (per `functions.tsv`: 56/53/62/62/63/35 KB for the
`0x40xxxx`..`0x45xxxx` pages, about 331 KB total), roughly 150 KB (~45%)
of `Maze.exe` code is the statically linked audio and Vorbis libraries rather
than game code [P: derived from address ranges].

**Protection/online boundary (documented only).** `0x42f740` resolves a family
of `DRM3_FunctionN` entry points (N up to 12) dynamically with `LoadLibraryA`/
`GetProcAddress` after a registry lookup under `SOFTWARE\WildTangent`
(`0x46514c`), and is called from `0x42f700`; game init (`0x404080`) invokes the
online setup `0x42c820`. `wtap.dll` (exports `_InitAP`, `_InitAP2`) is the
wrapper. We deliberately **did not analyze, patch or bypass** this layer
(project rule: never remove or alter DRM). Future work should treat these
functions as opaque.

## 8. Compiler conventions and calling conventions

* Compiler: Microsoft VC6-era (linker 6.0) [P]. 32-bit x86 only [C].
* C++ exception handling: MSVC `FuncInfo`/`UnwindMapEntry` tables are present
  in `Maze_unpacked.exe` (235 `FuncInfo`, 75+ `UnwindMapEntry` data items) and
  `ExceptionList` (FS:[0]) frames with handler stubs such as `0x4561b8`
  [C].
* Calling conventions (Ghidra heuristic counts in `Maze_unpacked.exe`:
  `__stdcall` 1381, `__thiscall` 369, `__cdecl` 367, `__fastcall` 224).
  Treat these as heuristic: Ghidra labels many VC6 member functions
  `__fastcall`/`__stdcall`. Hard evidence from MSVC name decoration in
  `wdengine.dll`: engine C APIs are `__fastcall` (`@geEngine_GetDriver@4`,
  `?geResourceFactory_RegisterClass@@YIHPBU...` where `YI` = `__fastcall`),
  and class methods are `__thiscall` (`@@QAE`/`UAE`) [C].
* Virtual dispatch: C++ objects with vtables (`0x45b420`, `0x45b440` assigned in
  `0x402370`) and COM vtable calls `(**(code **)(*p + off))(p, ...)` [C].
* Exports with plain C names use `__stdcall` (`DllGetClassObject`) or
  `__fastcall` decoration (`@name@N`) as shown above.

## 9. Resource loading and management (as seen from `Maze.exe`)

* Paths are relative to the executable's directory: `0x402370` strips the
  filename from `GetModuleFileNameA`. Many paths mix case and separators
  (`Media/ui/`, `media//font//`) so lookup is case-insensitive on Windows [C
  for the strings].
* Game data are loaded by the engine through `geVFile` (`geVFile_Open`,
  `geVFile_OpenNewSystem` imported by `webdriver.dll`; `vfile.c` in
  `wdengine.dll`). Containers are the proprietary `WLD3.*` family parsed by
  `webdriver.dll` `0x6702d3ec` (see FILE_FORMATS.md) [C].
* The engine tracks per-resource load state/priority and notifies on
  completion (`AddLoadCompleteNotification`, `WaitTilLoaded`,
  `GetLoadState`), implying asynchronous loading and downloading
  (`CWT_StopDownloads`, wininet usage) [P].
* `Maze.exe` uses plain CRT `fopen/fread/fwrite` only for its own `settings`
  file (writer `0x4049c0`, reader `0x404a90`, opener `0x41d2f0`). Layout:
  three 1-byte fields, one 4-byte field, one more 1-byte field, then
  `count` records each a fixed-size buffer followed by a 4-byte value, written
  field by field (no struct dump, so no padding), native little-endian [C];
  semantics (options and best scores) are [P], from the "Fullscreen/Music/Sound
  Effects" and "Best Scores" screens at `0x419740` / `0x416940`.
* Level data: `media/levels.wtxt` plus per-level `media/scenes/*.pxexp`
  (49 files, names like `m1..m10`, `e1..`, `r1..`, `t1..`, boss `mb1`, `eb1`,
  `rb1`, `tb1`) [P by names; contents are protected containers].

## 10. The recompiled native app (macOS arm64)

The sections above describe the original. The native build keeps its code and
replaces its host [C]:

* `Maze.exe`, the engine DLLs and Wine's `atl.dll`/`msvcp60.dll` are lifted
  to C++; `experiments/game_host` adds the module list, registry values and
  policies (which documents may open, one guest thread at a time).
* The runtime implements the Win32, DirectDraw/D3D7 and DirectSound calls on
  SDL3 (Metal) and FFmpeg; guest threads are host threads.
* Writes into the game folder go to an overlay under
  `~/Library/Application Support/cmrgame/`.
* Build and layout: `docs/BUILDING.md`; where it should go:
  `docs/SOURCE_PORT_ROADMAP.md`.
