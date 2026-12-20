# Analysis log

Chronological record of what was done, what worked, and what failed.
Confidence tags: **[C]** confirmed, **[P]** probable, **[U]** unknown.
All work is static: no binary from the archive was executed (the only
program run from the archive was `upx -d` on a *copy* of `Maze.exe`).

## Session 1

### Phase 1 - inventory
1. Inspected the repo: only `README.md`, `AGENTS.md`, `images/`, the ZIP.
   `.gitignore` already ignored zip/exe/dll/bin; appended `/local/`.
2. Listed the ZIP (`unzip -l`) before extracting; checked for absolute or
   `..` paths (none). Extracted to `local/original/`. 650 entries.
3. `tools/analysis/inventory.py` hashed every file (SHA-256) and summarized
   every PE. Result: all PE32 x86, none 64-bit. [C]
4. `Maze.exe` is UPX 1.24 packed (section names `UPX0/UPX1`, high entropy).
   Unpacked a **copy** with `upx -d` (compression, not protection). Kept
   under `local/`. Installer/utility classification is in
   `BINARY_INVENTORY.md`.

### Phase 2 - Ghidra pipeline
Everything is driven by `tools/analysis/ghidra.sh`.

Failed / fixed along the way:
- Only `ghidraRun` on PATH -> found `analyzeHeadless` in
  `/opt/homebrew/opt/ghidra/libexec/support/`.
- No default JRE; Ghidra 12.2 needs Java >= 25 -> use Homebrew `openjdk@25`.
- Ghidra wanted to write under `~/Library/ghidra` -> redirect with
  `_JAVA_OPTIONS=-Duser.home=<project>/home`.
- "Operation not permitted" creating the project inside the tool sandbox ->
  run `ghidra.sh` outside the sandbox (needs explicit permission).
- `brew install upx` needed network/write outside the workspace -> asked.
- `ExportStrings.java`: `DefinedDataIterator.definedStrings` does not exist
  in this Ghidra; iterate `listing.getDefinedData(true)` + `hasStringValue()`.
- `imports.tsv` mixed IAT slots with call sites -> split; added a `users`
  column.
- External callee names were blank in `calls.tsv` -> resolve through
  `ExternalReference.getExternalLocation()`.
- Benign analyzer message in `wdengine.dll`: "Invalid PNG data" (embedded
  resource scan). Ignored.

Outputs (local only): `local/analysis/ghidra_export/<program>/*.tsv`,
`decomp/<addr>.c` on demand.

### Phase 3 - architecture
- Followed the CRT entry (0x455cba) to the WinMain equivalent (0x402370), the
  `AtlAxWin` host, the control creation (0x401e60) and the game init
  (0x404080). [C]
- Confirmed with strings that the host loads a WildTangent WebDriver COM
  control by CLSID; both GUIDs also exist in `webdriver.dll`. [C]
- Looked for a per-frame callback in `Maze.exe`: none found yet. The only
  timing calls in the exe belong to the statically linked audio library, so
  the engine most likely owns the clock. [P]
- `msvcp71`/`msvcr71` and `SaveFileDLL.dll` are shipped but not imported by
  anything analyzed. Role unknown. [U]

### Phase 4 - file formats
- Surveyed all `media/` files with `tools/analysis/survey_resources.py`.
  The text-header grammar was validated on the whole corpus.
- First survey missed 49 `.pxexp` files: they carry an extra header line
  ("Design Studio Encryptor"). Regex extended; test added.
- FILE_FORMATS first said 298 files / start offset 134; corrected to 347
  files and start offsets 109/132 after the fix.
- Payloads are obfuscated/encoded. Decoding them was **deliberately not
  attempted** (see decisions in `AGENTS.md`).

### Tooling bugs worth remembering
- Rich header decode produced garbage: entries are
  `(vals[i] >> 16, vals[i] & 0xffff, vals[i+1])`.
- zsh: `Q="python3 ..."; $Q` does not word-split; use shell functions.

### Phase 6 - experiments (original code only)
- `cmr_core` (C++20): bounds-checked `ByteReader`, synthetic tagged header
  parser, glyph table parser, name-keyed resource registry with
  generation-checked handles, fixed-step driver with injectable clock.
  Builds warning-free under `-Wall -Wextra -Wconversion`; tests pass with
  ASan+UBSan on ARM64 macOS.
- Test mistakes fixed: `std::size_t{-1}` narrowing; a truncation test that
  expected failure when the header was already complete.
- `pkg-config` cannot find `sdl3` although the CMake config exists ->
  `find_package(SDL3 CONFIG)` with `CMAKE_PREFIX_PATH=/opt/homebrew`.
- Viewer (`experiments/viewer`, SDL3 + bgfx + GLM + Dear ImGui, original
  synthetic data only):
  - Dependencies pinned: bgfx.cmake `v1.178.9699-627`, GLM `1.0.3`,
    ImGui `v1.91.9b`, SDL3 from Homebrew.
  - The pinned bgfx is newer than most online examples. Differences hit:
    no `bgfx/platform.h`; window handle goes in `Init::swapChain.nwh`
    (not `platformData.nwh`); resize uses `bgfx::reset(flags, &SwapChain)`;
    `ImTextureID` is a 64-bit integer (use `static_cast`, not
    `reinterpret_cast`).
  - `bgfx_shader.sh` lives in the `bgfx` FetchContent source, not in the
    `bgfx_cmake` one: use `FetchContent_GetProperties(bgfx SOURCE_DIR ...)`.
  - shaderc output names are `<profile>/<name>.sc.bin`
    (profiles `metal`, `glsl`, `spirv`, `essl`).
  - Result: builds and runs 240 frames on Metal, exit code 0. A screenshot
    taken while it ran did not show the window (it opened behind the IDE),
    so the rendered image was **not visually verified**.
  - Windows x64 is configured in a preset but **untested**.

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

## Native-execution feasibility (18 Dec 2026)

Read-only. The Ghidra project and `local/analysis/ghidra_export/` were
not modified, re-imported, or deleted. The launcher was not modified.
No lifter was executed. No `WLD3` payload was decoded. Write-up:
`docs/NATIVE_FEASIBILITY.md`.

Measurements (export TSVs, PE data directories, `objdump --arch-name=x86`):

- `Maze_unpacked.exe` characteristics `0x10f` (`RELOCS_STRIPPED`);
  reloc directory size 0. Engine DLLs have reloc directories and
  distinct preferred bases.
- Game-range functions (`00404080`–`0042c820`): 1,386 x87 ops, 649
  `%fs` accesses, 1,208 `call [reg+disp]`, 42 `call reg`, 562
  `call [abs]`. Audio-range functions: 577 MMX uses (`pmaddwd`,
  `packssdw`, …) and 2,842 x87 ops. `wdengine.dll`: 21,349 x87 ops,
  no MMX, 69 SSE ops in `662701d6`–`662706aa`.
- Game code reaches the audio library only through nine functions in
  `00430070`–`004303e0`. Decompiled C exists for 30 of 2,356 Maze
  functions. `classes.tsv` is empty.
- `webdriver.dll` imports 186 `wdengine.dll` symbols by name,
  including `geWorld_AddWTPortal`. `wdengine.dll` exports `WTTimer`,
  `WTTicker`, `WTMutex`, `WTProfiler`.

Not done, so not claimed: any translator failing, a Genesis3D header
match, which `dx*drv` and which audio backend the played session used.

## Native interoperability experiments (18 Dec 2026, second pass)

Write-ups: `GENESIS3D_COMPARISON.md`, `COM_INTERFACES.md`,
`LIFTING_EXPERIMENTS.md`, `RUNTIME_OBSERVATIONS.md`, and the updated
`NATIVE_FEASIBILITY.md`. The Ghidra project was only read; the launcher was
not changed. One game run was added (`+file`, 90 s, unmodified `Maze.exe`).

**Correction.** `webdriver.dll` imports **492** `wdengine.dll` names (181 C,
311 C++), read from the PE import table. The "186" above came from the
Ghidra `imports.tsv`, which lists only the plain C names. Always count
imports from the PE tables, not the Ghidra export.

Failed, discarded or confounded approaches (so they are not repeated):

- **Layout-blind diff test.** Comparing public Genesis3D C against the DLL
  with the published struct layout gave 43 of 86 "different". The cause was
  the layout, not logic (see the `padded4` hypothesis). Two earlier false
  positives were also removed: random inputs violating preconditions
  (boxes with Min>Max, non-unit quaternions) and an ulp metric that blows
  up on cancelling sums (replaced by a scaled absolute tolerance).
- **`msvc_names` scope order.** Scope was decoded outermost-first
  (`Foo::Bar` printed as `Bar::Foo`); found by comparing with Ghidra names;
  fixed with a regression test.
- **Binding call sites to interfaces by vtable displacement.** Measured on
  `Maze.exe`: 373 `call [reg+disp]` sites, 161 on a typelib slot offset,
  median 18 candidate interfaces, none unique. Needs data flow, not offsets.
- **Emulator setup.** Unicorn aborts (exit 132) inside the agent sandbox;
  run it with full permissions. `FS_BASE` is not settable in 32-bit mode;
  a GDT with ring-0 selectors is used (RPL 3 selectors faulted).
- **RetDec.** `--stop-after bin2llvmir` writes no output (plain run works).
  It needs libcrypto 1.1: built OpenSSL locally and patched the binary with
  `install_name_tool` plus `codesign` because the Python re-exec strips
  `DYLD_*`. Raw output does not compile without `llvm_round_f64`,
  `__readfsdword`/`__writefsdword` (support header added).
- **Ghidra data typing.** `ghidra_assemble.py` guesses data layout from
  access sizes; it typed `float` constants as `double`, giving wrong
  `f2_trig`, `f2_poly`, `f3_retfloat`. Left as a negative result; a fix needs
  p-code access widths per global. `f5` failed to compile on pointer to
  `undefined4`; fixed with permissive typing flags (decompiler types are
  unreliable), not by editing the lifted code.
- **Harness state.** The reference LCG was shared across modules, so the
  per-module results depended on call order; reseeded per module.
- **`+file` attribution.** The `handle=` field in `NtCreateFile` is the
  address of the output slot, not the handle. Use `CreateFileW returning`.
  The first summarizer also attributed unrelated "not found" lines to the
  previous open and reported `settings`/`wdcaps.ded` as missing; checked
  against the raw log and rewritten.
- **Low-address probe.** `MAP_FIXED` clobbered the probe's own image when
  it was linked low (SIGBUS); now uses hint-only mapping. PIE slide put the
  image at 0x400000 and made it look unmappable. Under Rosetta,
  `-image_base` >= 0x100000 gives "rosetta error: invalid Mach-O magic"
  (cause unknown, not pursued).
- **Wine run.** The harness blocked one Wine launch as "launcher work";
  repeated with approval since it is a trace, not a launcher change.

## Recompilation evaluation (x86recomp), failed or abandoned approaches

- **Wine reference for MMX/x87.** Rosetta 2 does not alias MMX onto x87
  and gives non-architectural x87 transcendental bits; those records are
  declared in `tools/recomp/known_divergences.json`, not "fixed".
- **Offscreen 3DDEVICE target.** Draws silently went to the window back
  buffer (`Lock` read zeros). Sprint 1 made it an explicit error; sprint 2
  backs `OFFSCREENPLAIN|3DDEVICE` with a GPU render-target texture
  (patch 0008). Memory-only surfaces still fail by design (0005).
- **Hardware faults on arm64.** Hoisting the `try` or `-fno-inline` was
  not enough: clang infers `nounwind` for call-free functions even at -O0.
  Fix: noinline accessors with a never-taken may-unwind call.
- **`case_resume` fixture.** `&&recovered` was folded to 1 and hung under
  Wine; fixed with an opaque global plus `goto *f.resume`.
- **Host arguments.** `<exe> [game_dir [args]]`: passing a group name first
  made it the game directory. `cmr_recomp.py` now supplies the directory.
- **Not built:** recomp-toolkit, Recomp-Framework, SR, remill (inspected
  only: game-specific or library-only, see `docs/RECOMP_EVALUATION.md` §1).

## Recompilation sprint 2 (census, runtime fixes), failed or abandoned

- **HLE status from source.** `hle_registry.py` first read 300 chars before
  each macro for a "stub" comment, so one comment tagged its neighbours
  (found by a unit test). Now only the contiguous `//` block directly above
  counts. The status is still a heuristic. Census graph edges used
  lower-case names (duplicate Mermaid nodes); fixed with a display-name map.
- **Unbound texture stage.** Returning white for an absent texture would be
  wrong for stages that do not read TEXTURE. Adopted wined3d's rule (a
  stage reading TEXTURE with none bound becomes `SELECTARG1(CURRENT)`),
  opt-in for the ddraw device so D3D9 is unchanged. Real D3D7 behaviour [U].
- **ExceptionAddress.** KERNELBASE's address for `RaiseException` is not
  meaningful in an HLE; the function's own thunk (non-image) reproduces what
  handlers observe. Fault EIP is tracked only with `--track-eip` (one store
  per memory instruction; 0 inside x87 runs). Rejected: always-on tracking,
  host-PC to guest-EIP maps, tracking only SEH functions (wrong for callees).
- **`#DE` resume.** Retry needs the locals reloaded after the handler edits
  CONTEXT: `LIFT_RELOAD` plus a per-instruction retry label. A jump to an
  arbitrary EIP is unsupported (BadJump).
- **Wine for the MMX tag word.** Rosetta reports FFFF; `mmx_tag_all_written`
  pins the architectural 0xAAAA via `expect` instead.
- **Windows validation** is tooling only; no run was possible here.

### Sprint 3 failed approaches (flag: this file is over 300 lines)

- Wine `CT_ByReferenceOnly` test (hier4): Wine matches by-ref-only types,
  so the check was removed and replaced by a handler-order record.
- `ctl_initial` differed after the mmx group (`fninit`), not a runtime bug;
  fixtures now `fldcw` first. Clip lists must be banded like GDI regions.
