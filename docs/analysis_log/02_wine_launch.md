# Analysis log: compatibility launch attempts (Dec 2026)

Part of the chronological log (index: `docs/ANALYSIS_LOG.md`).
Tags: **[C]** confirmed, **[P]** probable, **[U]** unknown.


## Compatibility launch attempts (macOS Apple Silicon, Dec 2026)

Outcomes in order. Detail and evidence: `PROGRESS.md`, `docs/COMPATIBILITY.md`.

- **Vanilla Wine 11.0_1 / 11.23 (Gcenx, x86_64 under Rosetta 2): failed.**
  The 32->64 thunk in `wow64cpu.dll` faults (`+0x1135`, RIP-relative read
  taken as absolute `0x2EC5`) before `Maze.exe` runs.
- **Sikarugir CX 24.0.7 (wine-9.0): works** past that point. Needed:
  Template `Frameworks` libraries combined with `wswine.bundle`
  (`DYLD_FALLBACK_LIBRARY_PATH`), and an absolute rpath on the `wine`
  loader (the temp re-exec copy broke `@loader_path/../../`).
- **`regsvr32` of `webdriver.dll`**: exits OK but registers nothing because
  `DllRegisterServer` (`67046d5b`) is `xor eax,eax; ret`. The COM class is
  therefore registered by `reg add ... /reg:32` (see `tools/launch`).
  `pkill wineserver` lost registry writes; use `wineserver -k`.
- **Black output (SOLVED, see "Root cause" below).** `+ddraw`: ~1760 Flip and
  ~3530 DrawIndexedPrimitive in 40 s, windowed `DDSCL_NORMAL|MULTITHREADED`
  presenting a back surface by `Blt` through a clipper. `+file`: level list,
  fonts, particles and all 49 scenes load, then no more file access.
  Window-scoped captures (CGWindowList, ScreenCaptureKit) are black or
  show alpha-0 pixels, and the window is reported occluded, so these do not
  prove the screen content (Wine's macOS driver may composite GL outside
  the window layer). Tried without effect on the captures: virtual desktop,
  `RetinaMode=n`, `MaxVersionGL=2.1`, clicking and Return.
- **Black output: presentation ruled out, content/state suspected.**
  Mac driver values exist (UTF-16 strings of `winemac.so`):
  `OpenGLSurfaceMode` (`behind`/`transparent`), `ForceOpenGLBackingStore`,
  `SkipSingleBufferFlushes`, `RetinaMode`, `CaptureDisplaysForFullscreen`.
  `transparent` and `transparent`+backing store: still black (user).
  `+opengl` showed no `SwapBuffers` and format 21 (double-buffered), which
  looked like a front-buffer problem, but the original probe
  `experiments/compat_probe/ddraw_probe.c` (zig cc, `local/venv`) shows
  correct colour and a D3D7 triangle in windowed Blt mode and in the
  game's exclusive-fullscreen flip-chain mode, with default settings. The
  earlier front-buffer theory is therefore not the cause. The recurring
  `GL_INVALID_FRAMEBUFFER_OPERATION` at `context_gl.c:2339` is the initial
  clear of wined3d's own startup context and also occurs in the probe runs.
  Other traces: `+seh` shows only `SetThreadName` and a handled
  `RPC_S_SERVER_UNAVAILABLE`; `+winsock` shows only the host-name lookup;
  no registry or file access to `Maze.wtgc`/`wtap.dll`. The game keeps
  `C:\ProgramData\WildTangent\WebDriverConfig\wt3d.ini` and `export.dat`
  (engine defaults it writes itself).
- **wined3d Vulkan renderer (MoltenVK): dead end.** `Using the Vulkan
  renderer` is logged but `winemac` cannot `dlopen("libMoltenVK.dylib")`
  ("Failed to load libMoltenVK.dylib"), although the same library loads in
  an x86_64 process. A copied `libMoltenVK.dylib` loses its signature and is
  killed (exit 137) until re-signed with `codesign --force -s -`. Cause of
  the in-Wine failure not found (needs a debugger).
- **Tooling mistakes:** an accessibility `raise` call hung ~18 minutes;
  a screen-region capture grabbed an unrelated browser window and was
  deleted; one sandbox-blocked `osascript` call. See AGENTS.md notes.
- DXVK and D3DMetal in the Sikarugir template cover D3D 9-12 only; this
  game uses DirectDraw 7 / Direct3D 7 (and 5), which only wined3d serves.
- **Root cause of the black window: unregistered type library.** `+reg`
  showed `Typelib\{00000000-...}` opened ~3280 times, i.e. COM looked up the
  event interface without an IID mapping. The control's events (DISPIDs
  `0x13ec` tick, `0x13ee`, `0x13ef`) use the MSFT type library embedded in
  `webdriver.dll` (file offset `0x78a60`, `_IWTEvents`). `reg add` of only
  the CLSID (the earlier approach) never delivered them. Fix:
  `LoadTypeLibEx` + `RegisterTypeLib` (`tools/launch/regtlb/regtlb.c`).
  Verified on a fresh prefix with default Mac driver settings; the
  `OpenGLSurfaceMode`/`RetinaMode` values are not needed.
- **Crash at the end of a long session (18:20).** `launch.log` ends with an
  unhandled page fault at `wdengine.dll+0x58F55` reading `3F8001B4`
  (`FillDriverLayer`, `66258dc2`). Dangling-pointer reading, see
  OPEN_QUESTIONS 20. Wine's auto-started `winedbg` then blocked the process
  (critical-section timeouts). Not fixed: changing the DLL is not allowed,
  and a registry `AeDebug` change to avoid the hang is untested.
  `diagnose` now flags the page fault; its GL message is info only.
- **Failed/confounded approaches for the black window:** Mac driver values
  (tested while the content was black, so inconclusive), front-buffer /
  `SwapBuffers` theory, surface order and backing store, child window,
  threading, flip-chain mode (all disproved by `ddraw_probe`).
- **Debugger attempts:** `winedbg` crashes with a page fault in this wow64
  build (also with `--file`); `lldb` attach needs macOS Developer Mode,
  which was left disabled. Static RE plus `+reg` found the cause instead.
