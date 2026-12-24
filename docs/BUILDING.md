# Building

How to build what this repository contains. The game build needs your own
copy of *Crystal Maze*; nothing from it is in the repository, and nothing the
build produces from it may be committed or shared (`docs/PROVENANCE.md`).

## Requirements

- Apple Silicon Mac. Developed on macOS 27.2 with Xcode 27.3 (other versions
  untested).
- `brew install cmake ninja llvm@22 sdl3 ffmpeg pkg-config glslang
  spirv-cross upx` (tested versions in `tools/recomp/pins.json`).
- Rosetta 2, only for the Wine reference runtime that the setup uses to take
  `msvcp60.dll` and `atl.dll`. The built game does not use Rosetta or Wine.
- Ghidra 12 with JDK 25, for complete function coverage (`AGENTS.md`).
- Python 3.9+, `git`, and network access on the first setup.

Everything downloaded, derived or built goes under `local/` (ignored).

## The game application (macOS arm64)

```sh
# once
python3 tools/native/cmr_native.py setup          # toolchain, x86recomp
python3 tools/launch/cmr_launch.py setup-runtime  # pinned Wine (two DLLs)

# from your installed game folder
python3 tools/native/cmr_game.py stage --install "local/original/Crystal Maze"
tools/analysis/ghidra.sh import local/game/root/Maze.exe  # each exe and DLL
python3 tools/native/cmr_game.py build
python3 tools/native/cmr_app.py
```

Result: `local/build/app/Crystal Maze.app`. Double-click it, or:

```sh
open "local/build/app/Crystal Maze.app"
```

`stage` copies the install, unpacks UPX on the copy and adds the two Wine
DLLs. `build` lifts the modules to C++ and compiles them with the runtime.
`cmr_app.py` assembles a relocatable bundle: it copies the game files, copies
every non-system dylib inside, and signs it ad hoc for local use. It replaces
only a bundle it built before. The Dock icon is Lily's head, taken from
`crystalmaze.ico` in your staged copy. The same file is the icon source for
a future Windows or Linux package. It is not stored in the repository.

The bundle contains your game files and code derived from them. It also
contains FFmpeg built with GPL codecs. **Do not distribute it.**

## Where the app keeps data

| What | Path |
| --- | --- |
| Settings and high scores | `~/Library/Application Support/cmrgame/install/settings` |
| Engine configuration | `.../cmrgame/drive_c/.../WildTangent/WebDriverConfig/` |
| Crash and hang reports | `.../cmrgame/crashes/`, `.../cmrgame/hangs/` |
| Logs | `~/Library/Logs/CrystalMaze/` |

Nothing is written inside the bundle, so replacing or rebuilding the app keeps
your data. The game writes `settings` when it quits normally (Quit, closing
the window, Cmd-Q); a forced kill or crash loses that session's changes. The
first `cmr_app.py` run copies saves from development runs
(`local/game/userdata/cmrgame/`) if the app has none; it never overwrites.

## Development runs

```sh
python3 tools/native/cmr_game.py run --input-log --timeout 120
python3 tools/native/cmr_stress.py --runs 40 --jobs 3   # level-load crashes
```

Environment switches (prefix `CMRGAME_`): `BACKGROUND=1` (small unfocused
window, ignores the real keyboard and mouse), `TEST_INPUT=<file>` (scripted
input, lines `<seconds> goto x y|click|key <name> [secs]`, timed from the
first frame), `INPUT_LOG=1`, `TRACE=1` with `TRACE_FILTER`, `PARALLEL=1`
(let game threads run in parallel; reintroduces the load crash).
Use `SDL_AUDIO_DRIVER=dummy` for silent runs. When starting the bundle with
`open`, keep the input script outside `~/Documents`: macOS stops the app at a
folder-permission prompt otherwise.

## Tests

```sh
python3 -m unittest discover -s tests
python3 tools/recomp/regress.py --rebuild --patches  # against Wine records
python3 tools/native/cmr_native.py test              # smoke; opens windows
```

`regress.py --refresh` re-records the references under Wine; review the diff.

## Other targets

- `CMRNative.app` (`docs/NATIVE_APP.md`): our synthetic Win32 program on the
  same runtime; needs no game.
- `experiments/` viewer and core: `cmake --preset macos-arm64` in
  `experiments/`, then `cmake --build` and `ctest` with the same preset.
- Wine launcher for the original game: `docs/COMPATIBILITY.md`.

## Windows and Linux

Not built or run. The runtime and lifted code have only been compile-checked
for those targets (`docs/SOURCE_PORT_ROADMAP.md`, "Portability"). The steps
there are a plan, not instructions that have been tried.
