# Agents

- Make surgical edits: change only what the task needs and match nearby style.
- Follow the Google Style Guides: https://google.github.io/styleguide/
- When a prompt includes code changes, suggest a commit message as `<type>: <description>`.

## Project: Crystal Maze static analysis

Static reverse engineering and research on *Crystal Maze* (2003, WildTangent,
32-bit Windows). Start with `docs/OVERVIEW.md`.

### Structure

- `docs/` - findings: OVERVIEW, BINARY_INVENTORY, ARCHITECTURE, DEPENDENCIES,
  FILE_FORMATS, ANALYSIS_LOG (incl. failed approaches), OPEN_QUESTIONS,
  NATIVE_FEASIBILITY, GENESIS3D_COMPARISON, COM_INTERFACES,
  LIFTING_EXPERIMENTS, RUNTIME_OBSERVATIONS.
- `tools/binary_inspection/` - generic Python PE/hex/entropy/container tools
  (bounds-checked reader). CLI: `python3 tools/binary_inspection/bininspect.py`.
- `tools/analysis/` - `inventory.py`, `survey_resources.py`, `query.py`,
  `ghidra.sh`, `import_runtime.sh`, `ghidra_scripts/*.java`; native
  research: `g3d_compare.py`, `g3d_diff_test.py`, `pe_call_emu.py`
  (Unicorn), `typelib_dump/`, `typelib_report.py`, `wine_run.py`,
  `wine_trace_summary.py`, `wine_file_trace.py`.
- `tools/launch/` - validate, stage and launch a user-supplied install
  (macOS: Rosetta 2 + CrossOver-derived Wine; Windows: .reg helper).
  See `docs/COMPATIBILITY.md` and `PROGRESS.md`.
- `tools/recomp/` - x86recomp evaluation: `cmr_recomp.py` (setup, lift,
 build, diff), `regress.py`, `difftest.py`, pinned patches, census
 (`census*.py`, `hle_registry.py`), `compat_report.py`, Windows validation
 (`windows_bundle.py`, `windows_compare.py`, `windows/`). Fixtures and
 host in `experiments/recomp_*`. See `docs/RECOMP_EVALUATION.md`,
 `docs/COMPAT_CENSUS.md`, `docs/WINDOWS_VALIDATION.md`.
- `tools/native/` - native macOS app driver: `cmr_native.py` (build, run,
 verify, test, symbolicate, lldb), bundling, smoke suite. App sources in
 `experiments/native_app/`. See `docs/NATIVE_APP.md`. `cmr_game.py` lifts
 a user-supplied install and runs it for diagnostics, with the host in
 `experiments/game_host/`.
- `tests/` - Python unit tests with synthetic in-memory fixtures
  (`tests/fixtures/synthetic.py`). Never put real game bytes in fixtures.
  `tests/references/` holds Wine's recorded output for our own fixtures.
- `experiments/` - original C++20 code (CMake + Ninja): `core/` library and
  tests, `viewer/` (SDL3, bgfx, GLM, Dear ImGui). Platform-specific code is
  confined to `viewer/src/window.cpp`. Also C probes: `lift_fixtures/`
  (x86 fixtures, lifter harness) and `lowmap/` (fixed-address mapping).
- `local/` - everything derived from the game (extracted files, Ghidra
  project, exports, builds). Entirely gitignored; keep it that way.

### Rules (non-negotiable)

- Never remove, alter or bypass DRM/protection. Document it only.
- Never commit original binaries, assets, or bulk decompiler output.
- Never execute installers/uninstallers (`WTWebDriverInstall.exe`,
 `unins000.exe`, `Uninstall.exe`) or other unknown binaries from the
 archive. Exception (user-requested): the unmodified `Maze.exe` may be
 launched from the staged copy under `local/run/game` through the
 compatibility layer (`tools/launch`). Unpacking UPX (compression) is
 allowed, on a copy, via `upx -d`.
 Exception (user-approved, 2026-12-22): the recompiled `Maze.exe` and engine
 DLLs may run natively for diagnostics from a copy under `local/game`
 (`tools/native/cmr_game.py`). Ordinary runtime gaps may be fixed and the
 run repeated; stop at a major obstacle (protection, the game's ActiveX
 control, graphics). No patching.
- Do not decode or extract proprietary `WLD3.*` payloads.
- No destructive repository operations.
- Never overwrite `.env` without asking.

### Analysis conventions

- Ghidra pseudocode is imperfect. Do not invent semantics without evidence.
  Tag claims **[C]** confirmed, **[P]** probable, **[U]** unknown, and cite
  addresses (VA, 8 hex digits, e.g. `00455cba`).
- Record failed approaches in `docs/analysis_log/` (index:
  `docs/ANALYSIS_LOG.md`) and unknowns in `docs/OPEN_QUESTIONS.md`.
- Keep files under 300 lines; flag any that grow past it.

### Tooling

```sh
python3 -m unittest discover -s tests            # Python tests
python3 tools/analysis/inventory.py local/original --pe-table
tools/analysis/ghidra.sh import <exe>            # import + analyze + export
tools/analysis/ghidra.sh export <program>        # re-export TSVs
tools/analysis/ghidra.sh script <program> <Script.java> [args]
python3 tools/analysis/query.py <program> summary|func|callers|callees|tree|strings|imp|stringsin
python3 tools/launch/cmr_launch.py validate|setup-runtime|stage|register|build-helpers|launch|diagnose|regfile
UC_IGNORE_REG_BREAK=1 local/venv/bin/python tools/analysis/g3d_diff_test.py \
  <genesis-tree> <wdengine.dll> --layout padded4   # needs full permissions
local/venv/bin/python experiments/lift_fixtures/lift_check.py <dir> --tool ghidra
(cd experiments && cmake --preset macos-arm64 && cmake --build --preset macos-arm64 \
  && ctest --preset macos-arm64)
```

### Decisions and environment notes

- Ghidra 12.2 (Homebrew) needs JDK 25+ (`openjdk@25`); `ghidra.sh` sets
  `JAVA_HOME` and redirects `user.home`/tmp into `local/ghidra`. It must run
  outside the agent tool sandbox (project creation is otherwise refused).
- TSV exports live in `local/analysis/ghidra_export/<program>/`
  (program, memory, imports, exports, classes, datatypes, functions, calls,
  xrefs, strings). Decompiled C goes to `decomp/<addr>.c` on demand only.
- `*.exe`, `*.dll`, `*.bin`, zip are gitignored, so test fixtures are built
  in memory.
- C++: fixed-width integers for serialized values, explicit bounds-checked
  readers, RAII, no pointer-width assumptions, no platform code outside the
  window abstraction. Sanitizers via `-DCMR_SANITIZE=ON`.
- Viewer pins: bgfx.cmake `v1.178.9699-627` (new API: `Init::swapChain.nwh`,
  `reset(flags, &SwapChain)`), GLM `1.0.3`, ImGui `v1.91.9b`; SDL3 comes from
  Homebrew via `find_package(SDL3 CONFIG)` and
  `-DCMAKE_PREFIX_PATH=/opt/homebrew`. Configure needs network access.
- Compatibility runtime (macOS, all under `local/`): Rosetta 2 plus the
  Sikarugir CX 24.0.7 engine; vanilla Wine 11 faults in `wow64cpu` under
  Rosetta. The `wine` loader gets an absolute rpath (Wine re-executes from
  a temp copy where `@loader_path` breaks). Wine must run outside the agent
  sandbox. Use `wineserver -k` (never `pkill`) to flush the registry, avoid
  `+relay` in `WINEDEBUG`, and keep waits long: tool calls can take minutes,
  so use generous `timeout` values.
- The Wine launcher is the reference environment. Do not rewrite it or
  pursue the packaging gaps in `docs/PACKAGING.md` unless the user asks.
  Native-execution limits are in `docs/NATIVE_FEASIBILITY.md`.
- `register` also registers the WebDriver type library (needed for game
 events; without it the window stays black) via `local/tools/regtlb.exe`,
 built from `tools/launch/regtlb/regtlb.c` with `ziglang` in `local/venv`.
- Native research environment: Unicorn (`pe_call_emu.py`), RetDec and
  OpenSSL 1.1 builds live in `local/third_party` and `local/venv` and need
  full permissions (JIT, `DYLD`). Count imports from PE tables, not the
  Ghidra `imports.tsv` (it omits C++ names). Lifter results cover synthetic
  fixtures only; do not commit decompiler output.
- Never capture full-display or region screenshots (they capture unrelated
  windows); use window-scoped capture only.
