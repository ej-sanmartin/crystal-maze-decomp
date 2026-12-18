# Agents

- Make surgical edits: change only what the task needs and match nearby style.
- Follow the Google Style Guides: https://google.github.io/styleguide/
- When a prompt includes code changes, suggest a commit message as `<type>: <description>`.

## Project: Crystal Maze static analysis

Static reverse engineering and research on *Crystal Maze* (2003, WildTangent,
32-bit Windows). Start with `docs/OVERVIEW.md`.

### Structure

- `docs/` - findings: OVERVIEW, BINARY_INVENTORY, ARCHITECTURE, DEPENDENCIES,
  FILE_FORMATS, ANALYSIS_LOG (incl. failed approaches), OPEN_QUESTIONS.
- `tools/binary_inspection/` - generic Python PE/hex/entropy/container tools
  (bounds-checked reader). CLI: `python3 tools/binary_inspection/bininspect.py`.
- `tools/analysis/` - `inventory.py`, `survey_resources.py`, `query.py`,
  `ghidra.sh`, `import_runtime.sh`, `ghidra_scripts/*.java`.
- `tests/` - Python unit tests with synthetic in-memory fixtures
  (`tests/fixtures/synthetic.py`). Never put real game bytes in fixtures.
- `experiments/` - original C++20 code (CMake + Ninja): `core/` library and
  tests, `viewer/` (SDL3, bgfx, GLM, Dear ImGui). Platform-specific code is
  confined to `viewer/src/window.cpp`.
- `local/` - everything derived from the game (extracted files, Ghidra
  project, exports, builds). Entirely gitignored; keep it that way.

### Rules (non-negotiable)

- Never remove, alter or bypass DRM/protection. Document it only.
- Never commit original binaries, assets, or bulk decompiler output.
- Never execute unknown binaries or installers from the archive. Unpacking
  UPX (compression) is allowed, on a copy, via `upx -d`.
- Do not decode or extract proprietary `WLD3.*` payloads.
- No destructive repository operations.
- Never overwrite `.env` without asking.

### Analysis conventions

- Ghidra pseudocode is imperfect. Do not invent semantics without evidence.
  Tag claims **[C]** confirmed, **[P]** probable, **[U]** unknown, and cite
  addresses (VA, 8 hex digits, e.g. `00455cba`).
- Record failed approaches in `docs/ANALYSIS_LOG.md` and unknowns in
  `docs/OPEN_QUESTIONS.md`.
- Keep files under 300 lines; flag any that grow past it.

### Tooling

```sh
python3 -m unittest discover -s tests            # Python tests
python3 tools/analysis/inventory.py local/original --pe-table
tools/analysis/ghidra.sh import <exe>            # import + analyze + export
tools/analysis/ghidra.sh export <program>        # re-export TSVs
tools/analysis/ghidra.sh script <program> <Script.java> [args]
python3 tools/analysis/query.py <program> summary|func|callers|callees|tree|strings|imp|stringsin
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
