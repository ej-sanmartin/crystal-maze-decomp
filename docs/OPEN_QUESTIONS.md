# Open questions

Ordered roughly by value. Tags: **[U]** unknown, **[P]** probable.

## Architecture
1. **[Resolved]** Per-frame entry. DISPID `0x13ec` → `00401a60` →
   `004015e0` → `004046f0` → `0041ac50` → `0040ec20`
   (ARCHITECTURE.md §6). The COM methods called from inside `update`
   are still unnamed (question 2).
2. **[Partly resolved]** COM interface/vtable layout of the WebDriver
   control. Names, slots, parameter and return types are known from the
   type library (`docs/COM_INTERFACES.md`) [C]. Still open: which interface
   each of the game's `call [reg+disp]` sites uses (displacement alone is
   ambiguous). [U]
3. **Scripting.** Level and screen logic may be data driven (`levels.wtxt`,
   `.js` files in `local_assets/`). How much logic is in the exe versus
   script/data is unmeasured. [U]
4. **Role of `SaveFileDLL.dll`, `msvcp71.dll`, `msvcr71.dll`.** Shipped but
   not imported by the analyzed binaries. Possibly used by the launcher or
   the protection layer. [U]
5. **`wdcaps.ded` format.** Opened at startup (4 reads, 14,256 bytes); the
   content is not examined. [U]
6. **dx6drv / dx8drv / wtvh.dll** are named in strings but not shipped.
   Which driver is selected at run time, and by what rule? [U]

## File formats
7. **`WLD3.*` payload layout.** Header grammar is known and validated on all
   347 files; the payload is encoded and intentionally not decoded. A purely
   structural study (block sizes, tables, counts) may still be possible
   without decoding content. [U]
8. **`font.dat`:** header `[40, 50, 50, 32]` followed by 49 records of
   `(x, y, width, charcode)`; meaning of the header words and the three
   trailing words is unexplained. [U]
9. **`settings` file layout** was read from the writer/reader pair
   (0x4049c0/0x404a90): field-wise raw fwrite, never fclosed [C]. Byte 0
   follows the Music option [C]; other field meanings are guesses. [P]
10. **Time-window validity check** (error -7) in the WLD3 reader
    (0x6702d3ec). Purpose unclear; not investigated (it touches the
    protection layer, which is out of scope). [U]

## Out of scope on purpose
- DRM/protection internals (`wtap.dll`, `Maze.wtgc`, `DRM3_Function*`):
  documented as present only; never removed, altered or bypassed.
- Decoding or extracting proprietary assets for redistribution.

## Experiments / tooling
11. **Windows x64 build** of `cmr_core` and `cmr_viewer` is untested (only a
    CMake preset exists).
12. **Viewer visual check.** It ran 240 frames on Metal without errors, but
    the output was not seen. Run it by hand
    (`local/build/viewer/viewer/cmr_viewer`).
13. **Shaders** are loaded from the build directory (absolute path baked in
    via `CMR_SHADER_DIR`). A relocatable build should embed them.
14. **Dependency pinning:** bgfx.cmake pulls its own bx/bimg/bgfx revisions;
    record the resolved commits if a reproducible build is needed.

## Compatibility
15. **[Resolved]** Black game window on macOS: the WebDriver type library
    in `webdriver.dll` was not registered, so the control's events (DISPID
    0x13ec per-frame tick) were not delivered and `update` never ran [C].
    `register` now registers it; playable (user-observed).
20. **Crash during/after the credits (suspected).** Session log ends with
    `Unhandled page fault on read access to 3F8001B4 at address 66258F55`
    in `wdengine.dll` (RVA `0x58F55`), function `MaterialRes::FillDriverLayer`
    (`66258dc2`, name from analysis [P]). The fault address equals
    `0x3F800000 + 0x1b4`, matching the virtual call `(**(obj+0x1b4))()` on
    the object stored at `material+0xcc` (used for "Projection" materials).
    So that object's first dword was `1.0f`: a stale/dangling pointer [P].
    Not known: whether this is the credits (`0x412070`), whether it also
    occurs on Windows (heap reuse differs), or a Wine-only effect. Wine
    then launched `winedbg`, which hung the process. [U]
16. **Why `dlopen("libMoltenVK.dylib")` fails inside Wine** while it works in
    a plain x86_64 process; blocks wined3d's Vulkan renderer. [U]
17. **Role of CLSID `{a62fa99e-922e-4eca-a1d9-b54ef294a3cc}`** created at
    `WM_CREATE` in `CWT_WindowProc` (`6701d193`, via `6701c4a3`). Failure is
    skipped (`CoCreateInstance` result checked), so [P] optional. Observed:
    "class not registered" three times and the game keeps running [C]. Its
    role is still [U].
18. **`scripts/prodinfo.dat`** is opened by `Maze.exe` (thread 00c8) and does
    not exist in the install. Open fails (not found) and the game proceeds
    [C, `docs/RUNTIME_OBSERVATIONS.md`]; whether anything depends on it
    later is [U].
19. **Windows x86-64 launch** is untested: only `tools/launch/windows.py`
    (`.reg` text and a direct launch) exists. [U]
20. **[Resolved]** The shipped 0-byte `settings` is not a blocker; the game
    writes 158 bytes when it exits [C].

## Native execution
See `docs/NATIVE_FEASIBILITY.md` for the measured blockers.
21. **[Partly resolved]** Static translation. Two lifters were run on
    synthetic fixtures only (`docs/LIFTING_EXPERIMENTS.md`); no lifter has
    run on the game image. Other lifters, exception dispatch and VC6
    output are [U].
22. **[Resolved, partly]** Genesis3D drop-in. `webdriver.dll` imports 492
    `wdengine.dll` symbols (not 186; the Ghidra export omits the 311 C++
    ones). Compared with public Genesis3D: not a drop-in
    (`docs/GENESIS3D_COMPARISON.md`) [C]. Open: behavior of non-Math
    functions, the changed ABIs, the Actor/Physics API's whereabouts. [U]
23. **[Resolved]** Backends: DirectSound and D3D7 through `dx7drv`;
    `dx5drv` loaded but no older-interface traffic
    (`docs/RUNTIME_OBSERVATIONS.md`) [C]. Why `dx5drv` is loaded is [U].
24. **Changed Genesis3D functions.** `geXForm3d_Orthonormalize` differs from
    the public algorithm and the DLL also exports `..._PreserveZ`; the other
    nine ABI-changed functions are unexplained. Non-Math modules were not
    behavior-tested. [U]
25. **Typelib return types vs the real ABI.** Methods are declared to
    return values directly (not `HRESULT`); `float` in `ST0` and hidden
    `VARIANT` return pointers are inferred, not checked in disassembly. [P]
26. **Degenerate lock boxes.** wined3d warns `Box (0,0,0)-(N,0,0) is
    invalid` about 1,075 times per size. Whether a native D3D back end
    tolerates this is unknown. [U]
27. **Lifting: next tests.** Third lifter, guest-address translation,
    exception dispatch (`docs/NATIVE_FEASIBILITY.md` §6). [U]
28. **Windows x86-64** low-address probe and fixture runs (`lowmap`
    `win64.exe`, `host_win64.exe`) are built, not run. [U]
29. **Rosetta `-image_base` >= 0x100000** gives "invalid Mach-O magic";
    cause unknown. Non-PIE with a small `__PAGEZERO` works. [U]
30. **Which ACM codecs the game uses.** Five load after DirectSound; use is
    unobserved. [U]
31. **Licensing of the original binaries** (WildTangent/Eclipse terms): no
    EULA file was found; notices are inventoried in `docs/PROVENANCE.md`.
    The public Genesis3D license is Genesis3D Public License 1.01. Not
    legal advice. [U]
32. **Recompilation on real images.** x86recomp was only run on synthetic
    fixtures. Unimplemented sites, HLE gaps and `wtap.dll` on the play path
    for `Maze.exe` and the engine DLLs are unmeasured
    (`docs/RECOMP_FINDINGS.md` §4). [U]
33. **D3D7 untextured default stage.** x86recomp samples an absent texture
    as (0,0,0,1) so the default stage-0 MODULATE renders black; Wine renders
    the vertex colour. Real D3D7 behaviour is unverified. [U]
34. **x87/MMX reference.** The reference runs under Rosetta 2, which is
    not architectural for transcendental last bits, MMX/x87 aliasing and the
    tag word. 11 records are declared divergences. [U]
35. **C++ EH (`_CxxFrameHandler`) and handled-`#DE` re-execution** are
    untested/unsupported in x86recomp. [U]

## x86recomp (sprint 2)

- Is the unbound-texture rule (patch 0007) what real D3D7 hardware does,
  or only wined3d? Needs a Windows x86-64 run of `synth_stage0` [U].
- Are the Rosetta-attributed x87/MMX divergences really Rosetta's? The
  `expect` values are derived from the SDM; a Windows hardware run
  (`docs/WINDOWS_VALIDATION.md`) would confirm [U].
- How many of the 398 P0 gaps are on the live path? kernel32, user32 and
  msvcrt are not observable in the existing trace; needs a call trace
  (e.g. `+relay` replacement) or a lifted run [U].
- Does the engine use its own `dx7drv.dll` D3D7 path or the HLE `ddraw`?
  Affects which of the observed `ddraw` gaps matter [U].
- Does `--track-eip` cost matter for the real images (one store per memory
  instruction)? Not measured [U].
- C++ EH (patch 0013) gaps [U]: a `try` inside a catch handler of the same
  frame; pointer conversions (`catch (void*)`); exception specifications;
  `/EHa` SEH-to-`catch(...)`; `terminate`. Wine ignores
  `CT_ByReferenceOnly` while MSVC reportedly enforces it, so that rule is
  untested. The ESP-at-`[frame-4]` layout is verified against Wine only.
- Rosetta/Wine `fninit` leaves the x87 control word such that
  `_control87(0,0)` still reports 53-bit precision (0x9001F); the lifted
  runtime reports 64-bit (0x8001F) after `fninit`. Which is right for
  hardware is unverified; the `ctl_*` records start from `fldcw 0x27F` [U].
- Wine's ddraw `GetClipList` with a too-small buffer returns `DD_OK` and
  size 0, `SetClipList` ignores flags and a first `Initialize` succeeds;
  adopted as-is, not checked on Windows [P].
- Registry enumeration order and name case differ from Windows (see
  `docs/NATIVE_APP.md`) [C].

## Sprint 4

- Can Wine's lifted `msvcp60.dll` stand in for the game's? Strings,
  exceptions and one output stream match Wine; the game's own DLL, its
  stream classes and the licensing question are open (`docs/MSVCP60.md`) [U].
- Windows semantics of msvcrt behaviours matched to Wine only: scanf EOF
  rules, `_wcsicmp` difference value, `_stat` layout, `%p` width, decimal
  tie rounding [U for real Windows].
- Host libm vs the CRT for `sin`, `cos`, `exp`, `log`, `log10`, `pow` in the
  last bit; msvcrt's math is not the UCRT's correctly rounded one [U].
- Deliberate gaps: `__setusermatherr` handlers are never called,
  `_XcptFilter` returns 0, `_tzset` is a no-op, `operator new` never
  throws, non-finite `printf` under msvcrt is fatal, `_wcsicmp` folds ASCII
  only [P].
- `InitializeCriticalSectionEx` ignores its flags (a DebugInfo block is
  always allocated) [C].
- Is `liberty` conflict-free with patches 0003-0017? Not diffed
  (`docs/UPSTREAM_REVIEW.md`) [U].
- Remaining census gaps ranked by call sites are in
  `docs/COMPAT_CENSUS.md`; how many are on the live path of `Maze.exe` is [U].
- A long-running background `cmr-native --group all` (started before the
  final rebuild) crashed once on `ddraw::FormatFromPixelFormat` (unsupported
  pixel format, a named fatal). It did not reproduce on the current build
  (`--group all` completes; smoke 18/18); the cause was not identified [U].
- Windows hardware validation of everything above: not run.

## Sprint 5

- The current stop is inside the construction of the WebDriver ActiveX
  control (`shell32!SHGetSpecialFolderPathA`). What the rest of the control
  needs (ActiveX site interfaces, `wininet`, GDI), and DirectDraw, audio and
  `WLD3` loading, are unobserved in the lifted runtime [U].
- Whether the control or a later stage needs `wtap.dll` or the online unlock
  server to proceed is unknown [U]. Neither is to be bypassed.
- Unicode window procedures get UTF-16 only for `CREATESTRUCT` strings,
  `WM_SETTEXT`, `WM_GETTEXT` and `WM_CHAR`; other text messages pass
  unconverted [C].
- `regress.py regfix` once reported 13 mismatches (ini-file, MMX and x87
  records) right after a rebuild; 3 rebuilds and 25 reruns did not
  reproduce it [U].

## Sprint 6

The first Sprint 5 question is answered: the native run now reaches the main
menu, High Scores, level select and Level 1, and QUIT exits [C].

- After Escape in Level 1 the game closes its full-screen window and shows
  "GAME PAUSED! PRESS P TO RESUME." in the main window [C]. It stays
  windowed. P does nothing until the window is clicked, because Wine's
  `atl.dll` does not pass focus to the control [C]. Not compared with the
  game running under Wine, so which of this Windows also does is [U].
- Input by hand: one run's log shows physical clicks and keys reaching the
  guest [C]; the current input routing has only had scripted input [U].
- Back-buffer dumps (`SHOT_EVERY`) do not show what a window displays. The
  run first reported as playable showed a black window in front [C]; check
  the windows themselves (window-scoped capture).
- Audio: ADPCM goes through `msacm32` and the game opens the CoreAudio
  device; a captured mix holds menu and level sound [C]. Audible output
  has not been confirmed by a listener [U]. MS ADPCM with step sizes no
  encoder produces decodes differently from Wine's codec; the runtime
  follows the published algorithm [C].
- Moving output between windows and restoring the desktop mode have no
  automated test; they were checked by window capture [C].
- **[Resolved, partly]** A level load sometimes faulted on a loader thread
  (`ReportResources`, `66d03d84`, and other bad-pointer reads). The game's
  threads now run one at a time (patch 0084) [C]. A/B on one app binary,
  200 loads each, 2026-12-24: 8 crashes in 193 runs in parallel, 0 in 191
  one at a time (the other runs were closed by hand) [C]. The unsynchronised
  data itself is not identified [U]; a thread that blocks while holding it
  could still expose the race [U].
- `VariantChangeType` follows Wine for `UI4`/`UINT` to `I4`/`INT` (the bits
  are reinterpreted); real Windows may report overflow [U].
- `GetClipBox` ignores window overlap, and `SendMessageTimeoutA` does not
  model hung-window detection [C].
- Online high scores show "Not Available"; More Help opens the local page
  [C]. No score service is contacted.
- `Maze.exe` asks for `DRM0302.dll`, which is not provided; the game runs on
  to Level 1 without it [C]. It is left alone.

## Sprint 7 (2026-12-24)

Fixed after manual play: the `ShellExecuteExA` crashes (patch 0083), the
black background and distorted character in windowed mode (0085) and
settings lost at exit (0086) [C].

- After leaving full screen, F works only once the window has been clicked:
  the control takes focus on click (`6701a664`) [C]. Whether Windows differs
  is unverified [U].
- In full screen the game keeps a second, black "Crystal Maze" window behind
  the "WildTangent FullScreen" one [C].
- Real full screen on a Retina display, minimize/restore and app switching
  by hand are not verified for this build [U].
- Five levels completed by hand with no issue [C, user-observed].
  High-score name entry is not verified. Death, respawn and game over
  are (scripted) [C].
- Sound Effects toggle, simultaneous keys and key repeat are untested. The
  intro fly-over is silent; whether the original is too is unknown [U].
- Frame rate is about 51 per second (median 19 ms) in a background window;
  the original's cadence on Windows is unknown [U].
- `GetProcAddress` does not resolve the runtime's aliased exports (seen with
  msvcrt `fopen`/`fwrite`); static imports work [C].
- Level 1 load stalls drawing for about 0.75 s [C].
