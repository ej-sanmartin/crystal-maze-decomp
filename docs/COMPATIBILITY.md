# Compatibility and launch (Phase 1 audit + how to run)

Goal: run the **original, unmodified** `Maze.exe` from a user-supplied
install on Windows x86-64 and macOS Apple Silicon. The install is never
modified, redistributed or bypassed. Tags: **[C]** confirmed by
observation, **[P]** probable, **[U]** unknown. The game under Wine on macOS
is playable [C, user-observed]; Windows is untested [U]. The native app built
from your files is a separate path: `docs/BUILDING.md`, and below.

## 1. Verified vs hypothesis

| Claim | Tag | Evidence |
|---|---|---|
| `Maze.exe` is a UPX 1.24 packed 32-bit PE, ATL 3.0 host | C | `docs/BINARY_INVENTORY.md` |
| It creates the WebDriver COM control (`{FA13A9FA-...}`) in an `AtlAxWin` window | C | Ghidra `00403aa0`, `00401e60`; Wine log `AtlAxWinInit`, `OleClientSite_*` |
| `DllRegisterServer` in `webdriver.dll` is a no-op (`67046d5b`) | C | Ghidra size 3; `regsvr32` writes nothing |
| With that CLSID registered the engine loads and initializes | C | `+file`: level list, fonts, particles, 49 scenes read |
| The engine renders every frame via ddraw/d3d7 | C | `+ddraw`: ~44 Flip/s, draw calls, textures |
| Presentation mode: windowed, flip chain, `Blt` through a clipper | C | `+ddraw` (`SetCooperativeLevel` 0x408) |
| Title, menu, first level and full game are visible and playable on macOS | **C** | user-observed, fresh prefix, default driver settings |
| The WebDriver type library must be registered, or events (per-frame tick) are never delivered | **C** | `+reg`: `Typelib\{0000...}` opened ~3280 times before; media/ui, media/audio loaded after |
| `{a62fa99e-...}` is an optional helper | P | `6701d193` ignores failure |
| `scripts/prodinfo.dat` is optional | P | opened and not found; game proceeds |
| DRM client path works | U | `wtap.dll` is never opened in a 40 s run; out of scope |

## 2. Responsibilities

- **`Maze.exe`** (game shell, VC6-era, ATL 3.0): window, ATL control host,
  game logic and UI (`0x404080`..`0x42f600`), settings file
  (`0x4049c0`/`0x404a90`), online/DRM client calls (opaque, `0x42c820`..).
- **WebDriver DLLs** (`WebDriver/`, Genesis3D lineage): `webdriver.dll` COM
  control and window procedure (`CWT_WindowProc`, `67019999`);
  `wdengine.dll` scene graph, input, resource loader; `Dx7Drv.dll` /
  `Dx5Drv.dll` video drivers (DirectDraw/Direct3D 7 and 5); `Sound.dll`,
  `actorobject.dll`, `ObjectBundle.dll` plugins. [P for the split]

## 3. Dependencies and platform requirements

- 32-bit x86 Windows API: user32/gdi32, ole32/oleaut32 (COM, ATL),
  DirectDraw + Direct3D 7/5, DirectInput, DirectSound (via WebDriver),
  wininet/ws2_32, winmm, msacm32, msvcr71/msvcp71 (shipped). See
  `docs/DEPENDENCIES.md`.
- Registry: the WebDriver COM class (per-user or machine) and
  `SOFTWARE\WildTangent` (DRM client lookup, out of scope).
- Writes: `C:\ProgramData\WildTangent\WebDriverConfig\{wt3d.ini,export.dat}`
  created by the engine on first run [C]; `settings` in the game dir.
- Windows: native (WoW64) [P, untested]. macOS Apple Silicon: Rosetta 2 +
  Wine (x86_64). Vanilla Wine 11 fails; the CrossOver 24.0.7 engine works
  past process start [C].

## 4. File formats

Known: `WLD3.<kind>` container header grammar, `font.dat` glyph table,
`settings` layout (`docs/FILE_FORMATS.md`). `WLD3` payloads are encoded and
deliberately **not decoded**. Unknown: nature of the encoding (compression
vs. access protection is **not assumed**), `Maze.wtgc`, `wdcaps.ded`,
`.pxexp` scene format.

## 5. Build targets: what they actually do

| Target | Does it run the game? |
|---|---|
| `experiments/core` (`cmr_core`, tests) | No. Original C++ readers for documented headers. |
| `experiments/viewer` (`cmr_viewer`) | No. SDL3/bgfx scaffold drawing synthetic data. |
| `tools/launch/cmr_launch.py` | **Launches the original `Maze.exe`** via the compat layer. |
| `tools/analysis`, `tools/binary_inspection` | Static analysis only. |

## 6. Native vs compatibility vs unresolved

- **Native (ours):** `tools/launch`, `tools/binary_inspection`,
  `tools/analysis`, `experiments/*`, tests, docs.
- **Compatibility (third party, local/, not committed):** Rosetta 2,
  Sikarugir CX 24.0.7 Wine engine and Template libraries (pinned SHA-256
  in `tools/launch/macos.py`), a Wine prefix, ad hoc re-signing and an
  rpath added to the local `wine` loader.
- **Original (user-supplied, never modified):** everything under the install.
- **Unresolved:** Windows verification; audio/shutdown confirmation; DRM client
  behaviour; WebDriver helper CLSID; `prodinfo.dat`.

## 7. Run it

Never run `WTWebDriverInstall.exe`, `unins000.exe` or `Uninstall.exe`.

### macOS (Apple Silicon)

```sh
softwareupdate --install-rosetta --agree-to-license   # once
python3 tools/launch/cmr_launch.py validate "/path/to/Crystal Maze"
python3 tools/launch/cmr_launch.py setup-runtime      # downloads ~275 MB
python3 tools/launch/cmr_launch.py stage "/path/to/Crystal Maze"
python3 tools/launch/cmr_launch.py register           # COM class + typelib
python3 tools/launch/cmr_launch.py launch             # --seconds N to limit
python3 tools/launch/cmr_launch.py diagnose local/run/logs/launch.log
```

Wine does not start inside restricted sandboxes. `stage` makes an APFS
copy-on-write clone in `local/run/game`; the original is untouched.
`register` builds `local/tools/regtlb.exe` from `tools/launch/regtlb/regtlb.c`
(own code, pinned `ziglang`, needs network once; `build-helpers` does only
this) and runs it on the staged `webdriver.dll`. It calls `LoadTypeLibEx` +
`RegisterTypeLib`, i.e. writes registry keys only; the DLL is not modified.
Without it the window is black because the control's events are never
marshalled. Tested end to end on a fresh prefix: register ~25 s, then the
user played the first level and the full game with default driver settings.

### Windows x86-64 (untested)

```powershell
python tools\launch\cmr_launch.py validate "C:\Games\Crystal Maze"
python tools\launch\cmr_launch.py regfile "C:\Games\Crystal Maze" > wd.reg
# review wd.reg, then import it (per-user, WOW6432Node), then register the
# type library (needs a 32-bit regtlb.exe built from tools\launch\regtlb):
local\tools\regtlb.exe "C:\Games\Crystal Maze\WebDriver\webdriver.dll"
# then:
python tools\launch\cmr_launch.py launch --install "C:\Games\Crystal Maze"
```

### Presentation probe (own code)

`experiments/compat_probe/ddraw_probe.c` is an original DirectDraw 7 /
Direct3D 7 test (no game data). It cycles red/green/blue, optionally draws a
D3D7 triangle (`d3d`) and can use the game's exclusive-fullscreen flip-chain
sequence (`fullscreen`). Build with a local toolchain
(`python3 -m venv local/venv && local/venv/bin/pip install ziglang`):

```sh
local/venv/bin/python -m ziglang cc -target x86-windows-gnu \
  experiments/compat_probe/ddraw_probe.c -o local/probe/ddraw_probe.exe \
  -lddraw -luser32 -lgdi32
```

Run it with the same Wine environment as the game. On the M3 test machine
all three modes displayed correctly (user-observed), so the Wine/macOS
presentation path works [C]. The black game window turned out to be an
unregistered type library, not presentation (see 1).

## 8. Blockers

1. None on macOS. History: black window was caused by the unregistered
   WebDriver type library (fixed in `register`, ANALYSIS_LOG).
2. Suspected crash at the credits (OPEN_QUESTIONS 20), unconfirmed.
   Windows path unverified (OPEN_QUESTIONS 19); the Windows helper build
   (`build-helpers` venv paths) is untested. 3. Optional helpers (17, 18).

## Native recompiled app (macOS arm64)

No Wine or Rosetta at run time. Tags as above; "scripted" means input replayed
inside the app and checked by window capture, not by a person.

| Behaviour | State |
| --- | --- |
| Main menu, Options, level select, Level 1, pause, quit prompt | works [C, scripted]; menu and play also by hand |
| Arrow keys, P, Q, F, Esc | works [C, scripted]. F needs one click in the window after leaving full screen |
| Full screen on and off from Options, repeatedly | renders correctly [C, scripted, small test window] |
| Real full screen on the Retina display, minimize, app switching by hand | not verified for this build [U] |
| Menu music, level music, mute persisted | present in a recorded mix [C]; music heard by the user [C] |
| Settings and high scores across restarts | works [C] |
| Help, More Help (opens local pages in the browser) | works [C] |
| Online high scores | shows "Not Available"; no service is contacted [C] |
| Death, respawn, game over, return to menu | works [C, scripted] |
| Completing a level, later levels | five levels completed, no issue [C, user-observed] |
| High-score name entry | not tried [U] |

Measured 2026-12-24 on the development Mac, small background window:

| Measure | Value |
| --- | --- |
| Start to guest entry / window / 3D device / audio | 0.07 / 0.2 / 0.3 / 0.3 s |
| Level 1 load (longest stalled frame, 6 loads) | 0.74-0.81 s |
| Frame rate | about 51 per second, median 19 ms |
| CPU (one core = 100%) | 21-39% across menu and level |
| Resident memory, 6 load/quit cycles | 135-163 MB, no growth trend |
| Physical footprint (`sample`, menu) | 443 MB, peak 467 MB |
| Bundle size | 98 MB, 33 libraries |

