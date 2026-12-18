# Progress

Status legend: **[C]** confirmed by observation, **[P]** probable,
**[U]** unknown. The game is **not** claimed playable on any platform.

## Verified milestones (macOS Apple Silicon, M3, macOS 27.2)

| # | Milestone | Status |
|---|-----------|--------|
| 1 | Rosetta 2 installed; x86_64 Wine binaries run | [C] |
| 2 | Vanilla Wine Stable 11.0_1 / Devel 11.23 run `Maze.exe` | [C] fail: WoW64 thunk fault in `wow64cpu.dll+0x1135` under Rosetta |
| 3 | CrossOver-derived engine (Sikarugir CX 24.0.7, wine-9.0) runs `Maze.exe` past that fault | [C] |
| 4 | `Maze.exe` creates its "Crystal Maze" top-level window (ATL host) | [C] screenshot |
| 5 | WebDriver COM control instantiated and engine DLLs load (`Dx7Drv`, `Dx5Drv`) | [C] log, after manual COM registration |
| 6 | Game renders a frame (title/menu visible) | **[C] NOT achieved**: window is black |

## Blockers

1. **COM registration** [C]: `webdriver.dll` `DllRegisterServer`
   (`67046d5b`) is a 3-byte no-op, so `HKCR\CLSID\{FA13A9FA-...}` must be
   supplied externally (installer on real Windows; `reg add /reg:32` in the
   Wine prefix). Installers are not executed (AGENTS.md).
2. **Black window / GL errors** [C observed, cause U]: wined3d (ddraw/d3d7
   over Apple OpenGL) logs `GL_INVALID_FRAMEBUFFER_OPERATION` from `glClear`
   (`context_gl.c:2339`) and `FBO 0 is incomplete`. The engine cycles
   `Dx7Drv`/`Dx5Drv` probes. Hypotheses [U]: hidden/zero-size drawable;
   Apple GL core-profile limits; wrong driver selection.
3. Unregistered CLSID `{a62fa99e-922e-4eca-a1d9-b54ef294a3cc}` [C seen, role U].
4. DRM client path (`DRM3_Function*`) untested and out of scope to bypass.
5. Windows x86-64 launch path: not yet tested [U].

## Next actions

1. Retry rendering: ensure window is on-screen and foreground; try wined3d
   renderer registry options and other engines (Sikarugir Wine 11 CX,
   GPTK/D3DMetal, DXVK via MoltenVK) before concluding.
2. Write the validating launcher (`tools/launch/`): validate install,
   APFS-clone stage, register COM in prefix, launch unmodified `Maze.exe`,
   collect logs. Add unit tests with synthetic fixtures.
3. Phase 1 audit doc; AGENTS.md exception allowing launch of `Maze.exe`
   (installers stay forbidden); Windows instructions.
4. Phase 3 RE on init/shutdown, settings and the registry keys under
   `SOFTWARE\WildTangent` (`0046514c`).

## Pinned runtimes (downloaded to gitignored `local/tools`)

- Sikarugir Engines v1.0 `WS12WineCX24.0.7_7.tar.xz`
  sha256 `203f9e9f...fd1c`
- Sikarugir Template 1.0.31 sha256
  `39f8d3ee1bfbb6f106cddef7a6106159b49d4ac5427e7f138f1284e7091a81f5`
- Gcenx macOS_Wine_builds 11.0_1 / 11.23 (failed, see milestone 2)
