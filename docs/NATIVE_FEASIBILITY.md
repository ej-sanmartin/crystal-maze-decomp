# Native execution feasibility

Static study of what would have to be true for *Crystal Maze* to run
without Wine. The Wine launcher is the reference environment and was
not changed. The Ghidra project, TSV exports, and on-demand decompilations
under `local/` were only read.

Tags: **[C]** measured or already established in the other docs,
**[P]** probable, **[U]** not tested. Lifters were run only on synthetic
fixtures (§2a), never on game code. No `WLD3.*` payload was decoded.
Later experiments: `LIFTING_EXPERIMENTS.md`, `GENESIS3D_COMPARISON.md`,
`COM_INTERFACES.md`, `RUNTIME_OBSERVATIONS.md`.

"Native" here means an arm64 (or other non-x86) process that does not
host the original PE32 images under Wine or another x86 emulator.
On Windows the original `Maze.exe` already is native code; that path
is untested (OPEN_QUESTIONS 19) and is a different problem.

## 1. Images involved

Playable behavior under Wine uses more than `Maze.exe`. The exe does
not import the engine. It creates COM class
`{FA13A9FA-CA9B-11D2-9780-00104B242EA3}` [C, ARCHITECTURE.md]. The
engine is the WebDriver DLLs. `ddraw.dll`, `dsound.dll`, `atl.dll`,
and the VC6 CRTs are operating-system components, not in the archive.

| Image | Preferred base | Reloc dir (bytes) | `.text` span | Functions in export |
|---|---|---:|---:|---:|
| `Maze_unpacked.exe` | `00400000` | 0 | 368,640 | 2,356 |
| `webdriver.dll` | `67000000` | 43,892 | 348,160 | 2,309 |
| `wdengine.dll` | `66200000` | 28,040 | 520,192 | 2,962 |
| `actorobject.dll` | `66d00000` | 3,112 | 53,248 | 553 |
| `ObjectBundle.dll` | `65a00000` | 5,896 | 81,920 | 651 |
| `Sound.dll` | `65400000` | 4,468 | 65,536 | 517 |
| `dx7drv.dll` | `66b00000` | 1,264 | 40,960 | 200 |
| `dx5drv.dll` | `66a00000` | 460 | 24,576 | 116 |

`Maze_unpacked.exe` file characteristics `0x10f` include
`IMAGE_FILE_RELOCS_STRIPPED` [C]. The engine DLLs have base-relocation
directories and distinct preferred bases [C]. `wtap.dll` has an
encrypted `.aecode` section and is out of scope; one Wine trace showed
no access to it [C for that trace, U for every play path].

Instruction counts below are from a linear sweep of `.text`
(`objdump --arch-name=x86`). For `Maze.exe`, counts are limited to
bytes that fall inside a Ghidra function whose entry is in the named
range. Linear sweep can mis-decode embedded data; the MMX opcodes and
`call [reg+disp8]` forms cited below are specific enough to treat as
real.

Address ranges in `Maze.exe`, from ARCHITECTURE.md: game/UI
`00404080`–`0042c820` (541 functions, 147,080 bytes), online/DRM
`0042c820`–`00430070` (left opaque), audio library
`00430070`–`0044a670`, Vorbis/ogg `0044a670`–`004557c0`, compiler
helpers after that.

## 2. Static recompilation

Lift the x86 images to another architecture, or to IR that is then
compiled, and implement their external calls some other way.

### Demonstrated

1. **The external calls remain after a lift.** `dx7drv.dll` imports
   `DirectDrawEnumerateA` and resolves `DirectDrawCreateEx` at run
   time. D3D7 is reached from DirectDraw COM; there is no `d3d*.dll`
   import [C, DEPENDENCIES.md]. `Maze.exe` loads `ddraw.dll` and
   `dsound.dll` by `LoadLibraryA` (`00441623`). `webdriver.dll`
   imports `dinput`, `ole32`, `oleaut32`, `wininet`, `ws2_32`,
   `winmm`. A lifted image still needs those APIs.
2. **`Maze.exe` has no relocation metadata.** Absolute virtual
   addresses are baked in (example: `push $0x4560c6` in `00401022`).
   A lifter cannot use the PE reloc table for this image. The engine
   DLLs can be relocated [C].
3. **Floating point is x87, including in game code.** Inside game-range
   functions: 1,386 x87 instructions. Audio-library functions: 2,842.
   Vorbis-range functions: 1,495. `wdengine.dll` `.text`: 21,349.
   `webdriver.dll` `.text`: 4,164 [C]. x87 is a stack machine; a lift
   has to model that stack.
4. **MMX is present in the statically linked audio library only.**
   577 `%mm` uses in audio-range functions. Opcodes include `movq`,
   `movd`, `paddw`, `paddsw`, `pmaddwd`, `pmulhw`, `packssdw` [C].
   No MMX in `wdengine.dll`. `wdengine.dll` also has 69 SSE
   instructions, all between `662701d6` and `662706aa` (`movups` /
   `movaps`) [C]. Game code has no SSE.
5. **MSVC structured exception handling is present.** Game-range
   functions contain 649 `%fs` accesses (the SEH chain at `fs:[0]`).
   The image has 235 `FuncInfo` records and 75+ `UnwindMapEntry`
   records [C]. `0040ec20` installs an `ExceptionList` frame [C,
   decompilation].
6. **Many calls have no static target.** In game-range functions:
   1,208 `call [reg+disp]` (vtable / COM), 42 `call reg`, 562
   `call [abs]` (import slots, which do have a static DLL target).
   Whole-`.text` `call [reg+disp]` counts: `webdriver.dll` 2,905,
   `wdengine.dll` 1,313, `dx7drv.dll` 257, `ObjectBundle.dll` 211 [C].
   A lifter that keeps the original data bytes can emit these as
   indirect calls. A lifter that needs every edge resolved up front
   cannot get those edges from the call graph.
7. **The program is several images plus runtime loads.** Drivers
   `dx5drv` / `dx7drv`, `Sound.dll`, and `dsound.dll` are loaded by
   name [C]. `DRM3_Function*` is resolved with `GetProcAddress`
   [C, present; behavior out of scope].
8. **UPX is already handled.** The packed `Maze.exe` is not the image
   to lift. `local/analysis/unpacked/Maze_unpacked.exe` is a normal PE
   [C].

### 2a. Measured on synthetic fixtures

Tables and causes: `LIFTING_EXPERIMENTS.md`. 17 kernels, x86 PE from
`zig cc`, checked against the PE under Wine and native references [C]:

- Exact kernels: RetDec 3 (4 with support code), Ghidra plus support 7,
  union 8. Remill, rev.ng, McSema and others were not run **[U]**.
- 13 results compile and run but are **wrong** (RetDec 7, Ghidra 6):
  silent miscompilation, not rejection, is the dominant failure.
- Causes: lost register arguments, lost `EDX`, a dropped x87 body, untracked
  MMX registers, unresolved intrinsics, and global data typed wrongly or
  not materialized. Software `fs:[0]` made the frame chain exact; exception
  dispatch was **not** tested [U]. x87 differs by up to 2 ulp even when the
  lift is right [C].

Fixed-address mapping, measured with `experiments/lowmap` [C] (8 images:
`Maze.exe` at `0x400000` and the seven DLL bases):

| Process | Images mappable at their bases |
|---|---|
| macOS arm64, default | 0 of 8 (`ENOMEM`) |
| macOS arm64, `-pagezero_size 0x1000` | process is killed at start (exit 137) |
| x86_64 under Rosetta, default | 0 of 8 |
| x86_64, small `__PAGEZERO`, PIE | 7 of 8 (`0x400000` lost to the image slide) |
| x86_64, small `__PAGEZERO`, `-no_pie` | **8 of 8**, 3 of 3 runs |
| Windows x86-64 | probe builds; **not run** |

So an identity-mapped lift can run as an x86-64 process (Intel Mac, or
Rosetta on Apple Silicon, which is still translation) but never as an
arm64 process; arm64 needs guest-address translation on every access, which
neither lifter emits [C for the limit, P for the remedy].

### Not demonstrated

- Whether the live mixer is the MMX one (`WDR_MIXER_QUALITY_MMXP5` /
  `MMXP6` are names only) is **[U]**. The MMX bytes are in the image
  either way.
- The credits-time page fault in `MaterialRes::FillDriverLayer`
  (OPEN_QUESTIONS 20) is a runtime bug candidate. It is not evidence
  about translation.

## 3. Recovered-code portability

Treat Ghidra's C as something that can be recompiled, or reimplement
the game from the recovered control flow. `experiments/` is original
code (byte reader, synthetic header, glyph table, fixed-step clock,
synthetic viewer). It does not contain recovered functions.

### Demonstrated

1. **There is no recovered source tree.** The export has 2,356
   functions for `Maze.exe`. Decompiled C exists for 30 of them, 6 in
   `webdriver.dll`, and 1 in `wdengine.dll` (`66258dc2`). `classes.tsv`
   is header-only. Recovered types are PE structures, `FuncInfo`,
   `undefined1`/`undefined4`, and pointers [C].
2. **The decompilations that exist are not portable C.** `0040ec20`
   (`update`) is 401 lines: `void *this`, `undefined4` field offsets,
   `ExceptionList`, `extraout_ECX`, `unaff_EDI`, and calls through
   `(*DAT_004724f8 + 0xe4)` [C]. Same pattern in `00401e60` (13
   decompiler warnings) and `00404080`.
3. **The engine boundary inside game code is unnamed virtual calls.**
   The 1,208 `call [reg+disp]` sites are the calls a port would have
   to replace. The per-frame path is known
   (`00401a60` → `004015e0` → `004046f0` → `0041ac50` → `0040ec20`,
   DISPID `0x13ec`) [C]. The interface definitions are now known from
   the type library (30 interfaces, 2,158 methods, names and vtable
   slots), but a call site cannot be tied to its interface by
   displacement alone: no site has a unique candidate
   (`COM_INTERFACES.md`) [C]. Per-site binding is [U].
4. **The audio boundary is small.** Game-range functions call nine
   functions in `00430070`–`004303e0` (88 call sites; init `00404080`
   calls `00430070`). They have no recovered names [C for the edges,
   U for the roles]. The rest of that region is the `wdr_snd` 3.60 /
   FMOD-lineage library and Ogg Vorbis, identified by source-path
   strings [C for Vorbis paths, P for the FMOD lineage]. Those
   libraries are replaceable. The nine entries are the seam.
5. **Screen control flow is the portable part already written down.**
   States, timers, and screen functions are in ARCHITECTURE.md §6.
   The largest game functions are still engine-facing: help
   `004151e0` (3,882 bytes), title `0041acb0` (2,730), `update`
   `0040ec20` (2,557), ending `00412070` (2,316) [C sizes, P roles].
6. **Original 3D content is behind `WLD3.*`.** All 347 proprietary
   containers match the header grammar. The payload is encoded. The
   reader is `webdriver.dll` `6702d3ec`; the per-byte transform
   (`6702de1a`) was not recovered, and decoding it is out of scope
   [C]. `.ogg`, `.wav`, and `.png` are ordinary files and can be
   used as-is [C]. `font.dat` is a plain table and already has a
   parser in `experiments/core`.
7. **`webdriver.dll` is tied to this engine build.** It imports 492
   `wdengine.dll` symbols by name (181 C, 311 C++; an earlier "186" came
   from the Ghidra export, which omits the C++ ones), including `geWorld_Create`,
   `geWorld_Frame`, `geResourceFactory_RegisterClass`,
   `geWorld_AddWTPortal`, and `geWorld_DeleteWTPortal` [C].
   `wdengine.dll` exports `WTTimer`, `WTTicker`, `WTMutex`,
   `WTProfiler`, and `geWorld_RenderWTPortals` [C]. Compared with the
   public Genesis3D tree (`GENESIS3D_COMPARISON.md`): 152 of 626 public
   functions match by name and signature, 10 changed ABI, and 73-90% of
   what each middleware DLL imports from `wdengine` is not public [C].
   Where behavior was tested (Math, 86 functions) the code matches the
   public source only under a padded struct layout (16-byte vectors,
   4-wide matrix rows), with one different algorithm [C]. A public
   Genesis3D build is **not** a drop-in replacement.

### Not demonstrated

- That guessing struct layouts would make `0040ec20` compile and
  behave. Not attempted.
- That the nine audio entries match a published FMOD 3 API. Names
  were not recovered.
- That the state machine alone, fed with synthetic data, reproduces
  gameplay. `experiments/` draws synthetic data only [C].

## 4. Middleware compatibility

Keep the original machine code and replace the OS libraries under it,
or replace the engine with another library that satisfies the same
imports.

### Demonstrated

1. **The original images are PE32, Intel 80386.** An arm64 process
   cannot map them. On this Mac, any middleware host still needs an
   x86 execution mode or a translator. Wine under Rosetta 2 is that
   host, and the game is playable there [C, PROGRESS.md].
2. **The session that played required a specific COM setup.** The
   CLSID and the embedded type library must be registered.
   `DllRegisterServer` (`67046d5b`) returns success and writes
   nothing. Without the type library, DISPID `0x13ec` is not
   delivered and `update` never runs [C].
3. **Direct3D 7 is the rendering middleware, reached through
   DirectDraw.** The OpenGL path of wined3d presents the game [C].
   DXVK and the template's D3DMetal cover D3D 9–12 only
   [C, ANALYSIS_LOG.md]. The Vulkan/MoltenVK path fails inside Wine
   and is unnecessary while OpenGL works [C].
4. **A replacement engine has a concrete import list and still has
   to be a COM server.** Satisfying the 492 `wdengine` imports would
   not, by itself, replace `webdriver.dll`, the type library, or the
   `WLD3` reader. `ObjectBundle.dll`, `Sound.dll`, and the `dx*drv`
   DLLs are loaded dynamically on top of that [C].
5. **Keyboard input and audio were observed through Wine**
   [C, user-observed]. A traced run (`RUNTIME_OBSERVATIONS.md`) shows
   DirectSound (11 buffers, no waveOut), D3D7 fixed-function through
   `dx7drv` (zero calls on older DirectDraw/D3D interfaces; `dx5drv` is
   loaded, role [P] unused), `dinput` loaded but not called, and all
   engine DLLs at their preferred bases [C].

### Not demonstrated

- That a Win32 subset smaller than Wine can boot the game. The import
  tables are a lower bound on DLL names, not on which functions run.
  An earlier trace showed `ws2_32` doing a hostname lookup only;
  `wininet` was not shown to be required to play [C for that trace].
- Any DDraw7 wrapper other than wined3d (including dgVoodoo). Not run.
- A native Windows 10/11 run of this install. Not run.

## 5. Blockers by approach

| Blocker | Static recompilation | Recovered code | Middleware under the original x86 |
|---|---|---|---|
| PE32 cannot enter an arm64 address space | The lift is the point of the approach | Same, once the code is new source | [C] Still needs x86 execution. Wine already supplies it |
| DirectDraw / D3D7, COM, ATL, DirectInput, audio APIs | [C] Still called | [C] Must be reimplemented behind the virtual calls | [C] wined3d OpenGL works. No other D3D7 host was tried [U] |
| x87 in game and engine | [C] 1,386 in game functions, 21,349 in `wdengine`; fixtures: ST0 returns lost or dropped by one tool or the other, <=2 ulp loss | Irrelevant if the math is rewritten | Irrelevant (still x86) |
| MMX in `Maze.exe` audio | [C] bytes exist; fixtures: no lifter handles it unaided. Live mixer [U] | [C] Replace the library; seam is 9 functions | Irrelevant (still x86) |
| MSVC EH (`fs:[0]`, 235 `FuncInfo`) | [C] Frame chain lifts with a software TEB; dispatch [U] | [C] Visible in decompilations; not portable C | Irrelevant (still x86) |
| `Maze.exe` relocations stripped | [C] Lifter must recover absolute VAs; fixtures: data typing fails in both tools | Irrelevant | [C] Must stay at `0x400000` (maps in x86-64 non-PIE only) |
| Unnamed COM methods (1,208 virtual calls in game code) | Indirect calls can stay indirect if data is kept (fixture: both fail) | [C] Names/slots now known from the typelib; call-site binding [U] | Original vtables still used |
| `WLD3.*` payload | Original reader can be lifted with the DLL | [C] Blocks original levels. Headers, `font.dat`, ogg/wav/png do not | Original reader still used |
| This engine vs public Genesis3D | n/a | [C] Compared: public API covers 10-27% of imports; layout and algorithms differ | Original DLLs still used |
| Encrypted `wtap.dll` | Out of scope. Required on the play path [U] | Same | Same |

## 6. Revised assessment of the strategies

| Strategy | Evidence so far | Verdict |
|---|---|---|
| A. Original x86 images on a replaced OS layer | Plays under Wine [C]. Import surface, backend chain (D3D7 via `dx7drv`, DirectSound) and file I/O pattern are now measured [C] | Works today; not "no Wine" |
| B. Lift the PE32 images to x86-64 | Memory model works (8 of 8 bases, non-PIE). Lifters: 8 of 17 fixture kernels exact at best | No gain on Windows, where WoW64 should already run the originals [P]; on Apple Silicon it is still Rosetta |
| C. Lift to arm64 | Identity mapping impossible (0 of 8); needs a guest-address base on every access; neither lifter emits it; data typing fails; 13 silent wrong results | **Not shown feasible.** Hard parts are data layout and memory, not instructions |
| D. Reimplement the engine behind the 18 IIDs | Interface names and slots known; engine is Genesis3D-derived but 73-90% of its imports are non-public; no original assets may be decoded here | Not reachable to parity within the repository rules |
| E. Original x86 DLLs under a thin native host (user-mode x86 execution plus native Win32/DDraw7/DSound/ATL shims) | Import lists and the backend chain give the shim surface; ABI test tooling exists (`pe_call_emu.py`) | **Best candidate [P]**; not built. Needs an x86 execution engine |

Nothing measured says C is impossible in principle, but every fixture
category that matters here (absolute data, virtual dispatch, x87, MMX)
failed in at least one tool, mostly silently.

### Next experiments, ranked by uncertainty resolved per effort

1. A third lifter (Remill or rev.ng) on the same fixtures via the shim:
   are the failures tool-specific?
2. Guest-memory translation in the shim (base + 32-bit offset per access)
   on RetDec's `f1`/`f4`: is the memory limit removable generically?
3. A raised-and-handled exception fixture (dispatch, not just the chain).
4. Typed call-site binding (IID propagation) on `Maze.exe`.
5. Windows x86-64: run `lowmap` `win64.exe` and `host_win64.exe` (user).
