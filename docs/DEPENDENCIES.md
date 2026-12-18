# Dependencies

Static import tables come from the PE import directories (via
`tools/analysis/inventory.py` and Ghidra `imports.tsv`). "Dynamic" means a
library name string used with `LoadLibrary*` or a COM class created at run
time (names found in strings, call sites not always traced).

## Static import graph (DLL -> imported DLLs)

| Module | Imports |
|---|---|
| `Maze.exe` (unpacked) | kernel32, user32, advapi32, ole32, oleaut32, shell32, winmm, msacm32, msvcrt, msvcp60, atl |
| `webdriver.dll` | actorobject, ObjectBundle, wdengine, advapi32, dinput, gdi32, kernel32, msvcrt, ole32, oleaut32, shell32, user32, version, wininet, winmm, ws2_32 |
| `wdengine.dll` | avifil32, gdi32, kernel32, msvcrt, shlwapi, user32, winmm |
| `actorobject.dll` | kernel32, msvcrt, wdengine |
| `ObjectBundle.dll` | avifil32, gdi32, msvcrt, user32, wdengine |
| `Sound.dll` | advapi32, kernel32, msacm32, msvcrt, ole32, oleaut32, user32, wdengine, winmm |
| `dx5drv.dll` | ddraw, kernel32, msvcrt, user32 |
| `dx7drv.dll` | ddraw, kernel32, msvcrt, user32, wdengine |
| `SaveFileDLL.dll` | advapi32, kernel32, shell32 (statically linked CRT; `mscoree.dll` named in strings) |
| `wtap.dll` | advapi32, dinput8, iphlpapi, kernel32, ole32, oleaut32, shell32, user32 (not analyzed further) |
| `msvcp71.dll` | kernel32, msvcr71 |

Important: `webdriver.dll` imports `actorobject.dll` and `ObjectBundle.dll`
**by name** (static link), and those import `wdengine.dll`. `Sound.dll`,
`dx5drv.dll` and `dx7drv.dll` are loaded dynamically (below).

## Dynamic loading evidence

| Loader | Names | Evidence |
|---|---|---|
| `Maze.exe` | `ddraw.dll`, `dsound.dll` | strings `0x45c0e0`, `0x45c12c`; `LoadLibraryA` at `0x441623` |
| `Maze.exe` | DRM client DLL (registry-resolved) | `0x42f740` uses `LoadLibraryA` + `GetProcAddress` for `DRM3_Function*`. Opaque by policy |
| `webdriver.dll` | `dx5drv.dll`, `dx7drv.dll`, `dx8drv.dll` (not shipped), `sound.dll`, `wdengine.dll`, `dinput.dll`, `version.dll`, `wininet`, `ws2_32` | strings in `webdriver.dll` |
| `wdengine.dll` | `dx5drv`, `dx6drv` (not shipped), `dx7drv`, `dx8drv` (not shipped), `ddraw.dll`, `avifil32`, `shlwapi` | strings |
| `Sound.dll` | `dsound.dll`, `wtvh.dll` (not shipped) | strings (`wtvh.dll` also appears as `\wtvh.dll`) |

## COM identities seen

| Item | Value | Where | Tag |
|---|---|---|---|
| WebDriver control CLSID | `{FA13A9FA-CA9B-11D2-9780-00104B242EA3}` | wide string `Maze.exe` `0x4633dc`; `webdriver.dll` strings `CLSID:FA13A9FA-...` and binary GUID at file offset `0x5e818` | C that it is the WT control; P on CLSID role |
| WebDriver interface | `{BDB9B021-CAFF-11D2-9780-00104B242EA3}` | `Maze.exe` `0x463070`; `webdriver.dll` binary GUID at `0x5e648` | P |
| `IPersist` | `{0000010C-0000-0000-C000-000000000046}` | `Maze.exe` `0x45b870` | C |
| `IProvideClassInfo2` | `{A6BC3AC0-DBAA-11CE-9DE3-00AA004BB851}` | `Maze.exe` `0x45b880` | C (well-known IID) |

## Third-party code embedded in the binaries

| Component | Where | Evidence | Tag |
|---|---|---|---|
| Ogg Vorbis (`vorbis/lib`, `ogg/src`) | `Maze.exe` `0x44a670`-`0x455290` | source path strings (`vorbisfile.c`, `framing.c`, `floor1.c`, ...) | C |
| FMOD-3.x-lineage audio ("wdr_snd 3.60") | `Maze.exe` `0x430070`-`0x44a000` | `fsound*.c`, `output_*.c`, `format_*.c`, `mixer_fpui.c`, `WDR_MIXER_*` | P (names only) |
| zlib inflate 1.1.3 | `wdengine.dll` | string "inflate 1.1.3 Copyright 1995-1998 Mark Adler" | C |
| JPEG, PNG decoding | `wdengine.dll` | `JPEGMEM`, `BitmapRes::ReadFromPNG` | C |
| Genesis3D-lineage engine | `wdengine.dll`, driver DLLs | `Genesis20\Source\...`, `ge*` API, "Eclipse Entertainment" driver banner | P |
| LZ-style bitmap compression | `wdengine.dll` | `Bitmap\Compression\lza.c` path | P (path only) |
| MSVC 6 STL (`msvcp60`) | `Maze.exe` | `std::basic_string`, `std::locale`, iostream imports | C |
| ATL 3.0 (`atl.dll`) | `Maze.exe` | imports by ordinal 39/42/47, `AtlAxWin`, `ATL:%8.8X` | P |

## Runtime services and external endpoints (strings only)

`Maze.exe`: `http://www.wildtangent.com/download/` (driver download page),
`http://games.wildtangent.com`, a leaderboard redirector URL under
`wildboards.wildtangent.com`, `iexplore.exe`, registry `SOFTWARE\WildTangent`
and `Software\CLASSES\.htm\shell\open\command` (to open a browser). These were
read from the binary only; nothing was contacted.

## Host requirements for a faithful port (inferred)

DirectDraw 5/7 and Direct3D 5/7 class hardware (or software DDraw), DirectSound
or waveOut, DirectInput, an installed WT WebDriver COM registration, 16-bit or
better display. A portable reimplementation should not carry any of these;
see `experiments/` for platform-neutral replacements of the *concepts*.
