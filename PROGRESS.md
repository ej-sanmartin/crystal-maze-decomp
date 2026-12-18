# Progress

Tags: **[C]** confirmed by observation, **[P]** probable, **[U]** unknown.
The game is **not claimed playable** on any platform: no title or menu
screen has been observed. Details: `docs/COMPATIBILITY.md`.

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
| 10 | Game window shows content | **[C] black** (user-observed, default and with `OpenGLSurfaceMode=transparent` + `ForceOpenGLBackingStore=y`) |
| 11 | Visible title/menu on screen | **[U] not observed** |

## Blockers

1. **Game window is black, cause unknown.** The platform presents
   equivalent DirectDraw 7 / Direct3D 7 output correctly (milestone 9), and
   the game draws every frame (a textured mesh plus an untextured quad, then
   `Blt` to the primary). So the fault is game-side state or content, not
   the Wine/macOS presentation path [P]. Candidates: a stuck fade overlay,
   a wait on the WebDriver control (`Maze.wtgc` is never opened), missing
   `scripts/prodinfo.dat`. See `docs/OPEN_QUESTIONS.md` 15.
2. wined3d Vulkan/MoltenVK: `dlopen("libMoltenVK.dylib")` fails inside Wine
   (works outside). Dead end for now.
3. COM class `{FA13A9FA-...}` must be registered externally
   (`DllRegisterServer` is a no-op, `67046d5b`); done by `register`.
4. Windows x86-64 path untested. DRM client path untested, out of scope.

## Next actions

1. Find what the game waits for after the 49 scenes: Phase 3 RE of the
   frame-loop state machine around the render (`d3d_device7_Clear` caller)
   and of the WebDriver start-up that should open `Maze.wtgc`.
2. Phase 3: `+reg` reads, `prodinfo.dat`/`settings` behaviour, shutdown
   path, WLD3 encoding nature (headers only).
3. Test on real Windows; Phase 4 QoL options kept separate and opt-in.

## Runtime pins (downloaded into gitignored `local/tools`)

- Sikarugir Engines v1.0 `WS12WineCX24.0.7_7.tar.xz` sha256
  `203f9e9fd6c2cc77e6525d798a434ced326145db34a356355e05659d3445fd1c`
- Sikarugir Template 1.0.31 sha256
  `39f8d3ee1bfbb6f106cddef7a6106159b49d4ac5427e7f138f1284e7091a81f5`
