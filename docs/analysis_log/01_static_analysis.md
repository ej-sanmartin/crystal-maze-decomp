# Analysis log: Session 1, static analysis

Part of the chronological log (index: `docs/ANALYSIS_LOG.md`).
Tags: **[C]** confirmed, **[P]** probable, **[U]** unknown.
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
