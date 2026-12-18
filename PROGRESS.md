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

## Next actions

1. Windows: the user will test on a Windows build later; native macOS
   build in progress (user-driven, no Wine).
   Packaging gaps (user chose a double-click `.app`/Windows launcher):
   `docs/PACKAGING.md`.
2. Phase 3 for the native build: use the documented state machine and
   events (`docs/ARCHITECTURE.md` 6) to feed `experiments/core` and the
   viewer; file-format headers only, never decode WLD3 payloads.
3. Open: `+reg` reads, `prodinfo.dat`/`settings`, shutdown path.
4. Phase 4 QoL options stay separate and opt-in (none added yet).

## Runtime pins (downloaded into gitignored `local/tools`)

- Sikarugir Engines v1.0 `WS12WineCX24.0.7_7.tar.xz` sha256
  `203f9e9fd6c2cc77e6525d798a434ced326145db34a356355e05659d3445fd1c`
- Sikarugir Template 1.0.31 sha256
  `39f8d3ee1bfbb6f106cddef7a6106159b49d4ac5427e7f138f1284e7091a81f5`
