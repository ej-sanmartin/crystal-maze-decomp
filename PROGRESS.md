# Progress

Tags: **[C]** confirmed by observation, **[P]** probable, **[U]** unknown.
**macOS Apple Silicon: playable under Wine** [C]. The user played the
first level and then the full game on a fresh prefix with default driver
settings. Windows is untested. The end goal is a native build per platform
(`experiments/`); Wine is only a bridge. Details: `docs/COMPATIBILITY.md`.

## Verified milestones (macOS Apple Silicon M3, macOS 27.2)

| # | Milestone | Status |
|---|-----------|--------|
| 1 | Rosetta 2 installed; x86_64 Wine runs | [C] |
| 2 | Vanilla Wine Stable 11.0_1 / Devel 11.23 start `Maze.exe` | [C] fail: `wow64cpu.dll+0x1135` |
| 3 | Sikarugir CX 24.0.7 (wine-9.0) starts `Maze.exe` | [C] |
| 4 | "Crystal Maze" ATL host window created | [C] |
| 5 | WebDriver COM control created (needs manual COM registration) | [C] |
| 6 | Engine initializes: level list, fonts, particles, 49 scenes loaded | [C] `+file` |
| 7 | Per-frame render loop: ~44 Flip/s, draw calls, textures | [C] `+ddraw` |
| 8 | Reproducible launcher: validate, stage (APFS clone), register, launch, diagnose; fresh-prefix run passes | [C] `tools/launch`, 41 tests |
| 9 | Probe `ddraw_probe` (own code) shows colour+D3D7 triangle: windowed Blt, and exclusive-fullscreen flip chain | [C] user-observed |
| 10 | Root cause of the black window found: WebDriver type library was not registered, so control events (per-frame tick) never reached the game | [C] `+reg`, fix verified |
| 11 | `register` also registers the type library (own `regtlb.c`, built with pinned zig) | [C] `tools/launch`, 45 tests |
| 12 | Title/menu, first level and full game, keyboard input, on a fresh prefix with default Mac driver settings | **[C] user-observed** |
| 13 | Audio and sound effects work (Wine CoreAudio) | **[C] user-observed** |

Native-execution research (no change to the launcher), 88 Python tests:

| # | Milestone | Status |
|---|-----------|--------|
| 14 | Genesis3D vs `wdengine.dll`: 152 matching, 10 ABI-changed, public layout differs (padded structs); 86 Math functions behavior-tested | [C] `docs/GENESIS3D_COMPARISON.md` |
| 15 | Type library dumped (30 interfaces, 2,158 methods); IID use per binary; `wdengine` is COM-free | [C] `docs/COM_INTERFACES.md` |
| 16 | 17 lifting fixtures through RetDec and Ghidra: best 8 of 17 exact, 13 silent wrong results | [C] `docs/LIFTING_EXPERIMENTS.md` |
| 17 | Fixed-base mapping: arm64 0 of 8; x86-64 non-PIE 8 of 8 | [C] `experiments/lowmap` |
| 18 | Runtime: D3D7 fixed-function, DirectSound, 104 game files opened at startup, `prodinfo.dat` absent and ignored | [C] `docs/RUNTIME_OBSERVATIONS.md` |
| 19 | x86recomp (pinned, 11 patches, each with a test): 17 fixtures 251/251 exact; 3727 regression records, 0 silent wrong; synthetic 3-module app runs as native arm64 (126/126 vs Wine), no Wine/Rosetta/JIT | [C] synthetic only, `docs/RECOMP_EVALUATION.md`, `docs/RECOMP_FINDINGS.md` |
| 20 | Compatibility census of the 9 analysed game images (lifter run locally, nothing executed) with P0-P4 gaps; `compat_report.py` tracks three separate axes with a baseline diff | [C] static, `docs/COMPAT_CENSUS.md` |
| 21 | Windows x86-64 validation bundle, runner and comparison tooling | **Not run on Windows yet**, `docs/WINDOWS_VALIDATION.md` |

## Blockers

1. COM class `{FA13A9FA-...}` and its type library must be registered
   externally (`DllRegisterServer` is a no-op, `67046d5b`); done by
   `register` (class keys plus `regtlb.exe`).
2. wined3d Vulkan/MoltenVK: `dlopen("libMoltenVK.dylib")` fails inside Wine
   (works outside). Not needed: OpenGL path works.
3. Windows x86-64 path untested (needs `build-helpers`, `regtlb.exe`,
   `regfile`). DRM client path untested, out of scope.
4. **Crash, probably at the credits [P]:** `launch.log` of the
   18:20 session ends with `Unhandled page fault on read access to
   3F8001B4 at address 66258F55` (thread 0260, `wdengine.dll`
   `MaterialRes::FillDriverLayer`). Whether it was the credits is
   unconfirmed; Wine vs. original-bug is unknown (OPEN_QUESTIONS 20).

## Native build (Sprint 3)

A native arm64 `CMRNative.app` runs the synthetic multi-module app through
x86recomp with diagnostics, crash reports and a Wine-diffed regression
suite. It is not the game; see `docs/NATIVE_APP.md` for commands,
what it shows and what is unresolved.

## Next actions

1. Launcher and packaging work is frozen. Wine stays the reference
   environment (`docs/PACKAGING.md` is a record, not a queue).
2. Native execution: Sprint 4 closed DirectDraw v1, COM/typelibs, input,
   sync and msvcrt breadth (patches 0017-0034; `docs/UPSTREAM_REVIEW.md`).
   Next: decide on lifting Wine's `msvcp60.dll` (`docs/MSVCP60.md`), then
   the first lifted run of a real image. Do not decode `WLD3` payloads.
   The census lifted the game images locally; nothing was executed.
3. Windows: validation tooling is ready (`docs/WINDOWS_VALIDATION.md`);
   not run on hardware yet (issue #4).
4. Open on the reference run: shutdown path, credits page fault (not
   reproduced in the traced runs), which `IWT*` methods are called.
   Answered: `prodinfo.dat`/`settings`, driver and audio backend.

Tracked on GitHub (ej-sanmartin/crystal-maze-decomp): #1 Ghidra export
omits C++ imports, #2 credits page fault, #3 degenerate lock boxes, #4 Windows
validation, #5 lifting follow-ups, #6 call-site binding, #7 Genesis3D changed
functions, #8 `dx5drv` / ACM codecs.

## Runtime pins (downloaded into gitignored `local/tools`)

- Sikarugir Engines v1.0 `WS12WineCX24.0.7_7.tar.xz` sha256
  `203f9e9fd6c2cc77e6525d798a434ced326145db34a356355e05659d3445fd1c`
- Sikarugir Template 1.0.31 sha256
  `39f8d3ee1bfbb6f106cddef7a6106159b49d4ac5427e7f138f1284e7091a81f5`
