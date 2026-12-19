# Overview

Static reverse-engineering and technical research on *Crystal Maze* (2003,
WildTangent, 32-bit Windows), run from an Apple Silicon Mac. Goal: understand
how the game and its runtime are built, and practice portable, safe
techniques in original code.

Rules of the project (details in `AGENTS.md`):
- Static analysis only. Unknown binaries/installers are never executed.
- DRM is never removed or altered. Protection code is documented, not touched.
- Original binaries, assets and bulk decompiler output are never committed
  (everything under `local/` is gitignored).

## What is where

| Path | Content |
|---|---|
| `docs/BINARY_INVENTORY.md` | Archive layout, hashes, PE facts, classification |
| `docs/ARCHITECTURE.md` | Startup, WildTangent runtime, subsystems (with addresses) |
| `docs/DEPENDENCIES.md` | Import graph and dynamic dependencies |
| `docs/FILE_FORMATS.md` | Container grammar, font table, settings file |
| `docs/ANALYSIS_LOG.md` | Chronological log, including failed approaches |
| `docs/OPEN_QUESTIONS.md` | What is still unknown |
| `docs/NATIVE_FEASIBILITY.md` | Blockers for native execution, static recompilation, recovered code, middleware; ranked strategies |
| `docs/GENESIS3D_COMPARISON.md` | `wdengine.dll` vs public Genesis3D: interfaces, behavior, lineage |
| `docs/COM_INTERFACES.md` | Type-library metadata, IID use per binary, ABI notes |
| `docs/LIFTING_EXPERIMENTS.md` | RetDec and Ghidra on 17 x86 fixtures, per-failure causes |
| `docs/RUNTIME_OBSERVATIONS.md` | Traced run: backends, DLL load order, file access |
| `tools/binary_inspection/` | Generic bounds-checked PE/hex/entropy tooling (Python) |
| `tools/analysis/` | Inventory, resource survey, Ghidra wrapper/scripts/query |
| `tests/` | Unit tests on synthetic, in-memory fixtures |
| `experiments/` | Original C++20 code: `cmr_core` and the SDL3/bgfx viewer |
| `local/` | Extracted game, Ghidra project, exports, builds (gitignored) |

## Headline findings

- `Maze.exe` (UPX 1.24, VC6-era, 32-bit) is a thin ATL host. It creates a
  WildTangent WebDriver COM control by CLSID inside an `AtlAxWin` window and
  drives game screens through it. [C]
- The runtime (`webdriver.dll`, `wdengine.dll`, `actorobject.dll`,
  `ObjectBundle.dll`, `Sound.dll`, `dx5drv.dll`, `dx7drv.dll`) is a
  Genesis3D-lineage engine with DirectDraw/Direct3D 5/7 drivers, loaded
  dynamically. [C] for the modules, [P] for the lineage.
- `Maze.exe` also contains a statically linked audio library and Ogg Vorbis
  (about 45% of its code). [C]
- Game data uses proprietary `WLD3.<kind>` text-header containers with an
  encoded payload. Header grammar validated on all 347 files. [C]
- Native execution without Wine has measured obstacles: x87 and MSVC
  exception handling, unnamed COM virtual calls, stripped relocations
  in `Maze.exe`, and encoded `WLD3` payloads. No static translator has
  been run, so a tool failure is not claimed. See
  `docs/NATIVE_FEASIBILITY.md`. [C for the measurements]

## Reproduce

```sh
# Python tools and tests
python3 -m unittest discover -s tests

# Inventory (after placing the ZIP in the repo root and extracting to local/)
python3 tools/analysis/inventory.py local/original --pe-table

# Ghidra (needs JDK 25 and must run outside the tool sandbox)
tools/analysis/ghidra.sh import local/analysis/unpacked/Maze_unpacked.exe
python3 tools/analysis/query.py Maze_unpacked.exe summary

# C++ experiments
(cd experiments && cmake --preset macos-arm64 \
  && cmake --build --preset macos-arm64 && ctest --preset macos-arm64)

# Viewer (network needed at configure time)
cmake -S experiments -B local/build/viewer -G Ninja \
  -DCMR_BUILD_VIEWER=ON -DCMAKE_PREFIX_PATH=/opt/homebrew
cmake --build local/build/viewer --target cmr_viewer
local/build/viewer/viewer/cmr_viewer
```
