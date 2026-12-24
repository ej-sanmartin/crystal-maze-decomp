# crystal-maze-decomp

![Crystal Maze, an isometric maze with Lily collecting green crystals](images/crystal-maze.jpg)

*Crystal Maze* is a 2003 isometric action game for Windows,
developed and published by WildTangent, Inc.

Screenshot and game © WildTangent, Inc.
This repository does not include the game.

Research on keeping the game usable on modern systems: static analysis, a
Wine-based launcher, and a static recompilation of the 32-bit x86 code. This
is not a source port; `docs/SOURCE_PORT_ROADMAP.md` says what one would take.

## Status

| What | State |
| --- | --- |
| Game under the Wine launcher, macOS Apple Silicon | playable |
| Game under the Wine launcher, Windows | untested |
| Game recompiled to native arm64, from your files | playable in private testing: menu, level 1, sound, saves; not every level tried |
| Game recompiled for Windows or Linux | not built |
| `CMRNative.app` | native, runs our own synthetic Win32 program, not the game |

## Requirements

- An Apple Silicon Mac. Developed on macOS 27.2 with Xcode 27.3; other
  versions are untested. The launcher also needs Rosetta 2.
- Homebrew: `brew install cmake ninja llvm@22 sdl3 ffmpeg pkg-config
  glslang spirv-cross` (tested versions: `tools/recomp/pins.json`).
- `git`, Python 3.9 or later, and network access for the first setup.

Everything downloaded or built goes under `local/`, which git ignores.

## Native runtime (no game needed)

```sh
python3 tools/native/cmr_native.py setup    # once: toolchain, x86recomp
python3 tools/native/cmr_native.py build
python3 tools/native/cmr_native.py test     # smoke suite; opens windows
python3 tools/native/cmr_native.py run --open
```

Output: `local/build/native/Release/CMRNative.app`. See
`docs/NATIVE_APP.md`.

## Your copy of the game

Put your installed game folder at `local/original/Crystal Maze`. To build a
private native app from it (details and data locations in
`docs/BUILDING.md`):

```sh
python3 tools/native/cmr_native.py setup
python3 tools/launch/cmr_launch.py setup-runtime
python3 tools/native/cmr_game.py stage --install "local/original/Crystal Maze"
tools/analysis/ghidra.sh import <file>   # each exe and DLL in local/game/root
python3 tools/native/cmr_game.py build
python3 tools/native/cmr_app.py          # local/build/app/Crystal Maze.app
```

The app holds your game files and code derived from them: do not share it.

Or play the unmodified game under Wine (`docs/COMPATIBILITY.md`):

```sh
python3 tools/launch/cmr_launch.py validate "local/original/Crystal Maze"
python3 tools/launch/cmr_launch.py stage "local/original/Crystal Maze"
python3 tools/launch/cmr_launch.py register
python3 tools/launch/cmr_launch.py launch
```

## Tests

```sh
python3 -m unittest discover -s tests
python3 tools/recomp/regress.py --rebuild --patches   # against Wine records
```

Wine's recorded output for our own fixtures is in `tests/references/`.

## Layout

| Path | Contents |
| --- | --- |
| `experiments/` | our C and C++: hosts, fixtures, viewer |
| `tools/recomp/patches/` | generic changes to x86recomp |
| `tools/` | build, launch, analysis and inspection scripts |
| `tests/` | unit tests and reference records |
| `docs/` | findings; start with `docs/OVERVIEW.md` |
| `local/` | everything derived, downloaded or built (ignored) |

## Legal

The game, its assets and its code are not part of this repository, and
generated source from them must not be committed. Copy protection is
documented, never removed or bypassed. The patches in `tools/recomp/patches/`
apply to [x86recomp](https://github.com/Awis13/x86recomp) (MIT, see the
`LICENSE` beside them). Wine (LGPL-2.1+) is downloaded by the setup scripts
and is not redistributed. This repository has no license of its own yet.
