# Packaging gap analysis: double-click builds for macOS and Windows

Goal (user choice "B"): a per-platform app that runs the user's own,
unmodified install without manual scripts. Nothing from the game and no
third-party runtime is committed or redistributed by us; the app downloads
pinned, hash-checked components on first run, as `setup-runtime` does today.

Tags: **[C]** confirmed, **[P]** probable, **[U]** unknown.

## 1. What "native" means here

- The original `Maze.exe` is a 32-bit x86 Windows program (ATL, COM,
  DirectDraw/Direct3D 7). It cannot be recompiled or run natively on macOS.
- **Windows:** `Maze.exe` already runs natively (WoW64); no build and no SDL
  involved. The package is only registration plus a launcher. [P, untested]
- **macOS (B):** a native `.app` shell around Rosetta 2 + pinned Wine. The
  game itself still runs through the compat layer. [C: works from scripts]
- SDL3/bgfx (`experiments/viewer`) is for a future own engine (option A) and
  is not used by B. The viewer scaffold builds; it draws synthetic data only.

## 2. Gaps for the macOS `.app`

| # | Gap | Status |
|---|-----|--------|
| 1 | App bundle: `Info.plist`, executable, generic icon (no game art) | missing |
| 2 | Interpreter: launcher is Python 3.9 (Xcode CLT here); a clean Mac may lack it | missing |
| 3 | First-run flow: pick install folder (native dialog), `validate`, Rosetta check/prompt, download engine ~275 MB, `stage`, `register` | scripted only |
| 4 | `register` builds `regtlb.exe` with `ziglang` from PyPI (network, ~100 MB) | works; heavy for an app |
| 5 | Relocatability: `install_name_tool -add_rpath` uses an absolute path; the runtime must live in a fixed per-user directory (`~/Library/Application Support/<app>`) or be re-patched on move | works only under `local/` |
| 6 | Per-user data location instead of `local/` (prefix, stage, logs) | missing |
| 7 | Stage uses APFS clone; non-APFS volumes need a normal copy fallback | [U] |
| 8 | Crash handling: Wine auto-starts `winedbg`, which hangs the process; `AeDebug` change untested | missing |
| 9 | Clean quit: `wineserver -k` on exit, no orphan processes | partial |
| 10 | In-app diagnostics: show `diagnose` findings and log path | CLI only |
| 11 | Signing: ad hoc re-sign of the patched loader works; no Developer ID or notarization (local use only) | [C] local |
| 12 | Licensing: Wine/CrossOver sources are LGPL; we only download, never bundle | policy |

## 3. Gaps for Windows

| # | Gap | Status |
|---|-----|--------|
| 1 | **`regfile` registers the CLSID only, not the type library**; without it the game likely shows the same black window as on macOS [P] | missing |
| 2 | `helpers.helper_paths` assumes `venv/bin/python` (Windows: `Scripts\python.exe`) | missing |
| 3 | Option: ship the type-library keys as a reviewable `.reg` instead of building `regtlb.exe`, or run `regtlb.exe` built by `build-helpers` | to decide |
| 4 | DirectDraw 7 on current Windows 10/11 (compat shims, DPI) | [U], user will test |
| 5 | Per-user registration (HKCU WOW6432Node) | done in `regfile` |

## 4. Game-side blockers independent of packaging

- Suspected crash at the credits: page fault in `wdengine.dll`
  (`66258F55`, OPEN_QUESTIONS 20). Unconfirmed on Windows.
- Windows and macOS share the same original binaries, so a latent original
  bug would show on both; a heap-layout difference could hide it on one.

## 5. Suggested order

1. Windows registration parity (type library) and path fixes (small).
2. macOS: move runtime/prefix/stage to a per-user directory; add
   `AeDebug` handling and clean shutdown; test crash and quit.
3. Wrap as `.app` (bundle script + minimal first-run dialogs via
   `osascript`), keeping Python only if a bundled interpreter is not needed.
4. Decide on shipping the typelib as `.reg` to drop the zig dependency.
