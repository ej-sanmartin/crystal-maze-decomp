# Runtime observations (Wine reference environment)

What the unmodified `Maze.exe` does at run time under the existing Wine
setup, compared with the static hypotheses. Nothing here changes the
launcher. Tags: **[C]** observed in a trace, **[P]** probable, **[U]**
unknown. All traces are gitignored under `local/`.

## Method

| Tool | Use |
|---|---|
| `tools/analysis/wine_run.py` | Runs an exe under the existing Wine with a chosen `WINEDEBUG`; stops the wineserver with `wineserver -k`. |
| `tools/analysis/wine_trace_summary.py` | Per-channel line counts, top functions, DLL load order and warnings from a trace (`<log> --top N --json FILE`). |
| `tools/analysis/wine_file_trace.py` | Per-file and per-extension open/read statistics from `+file`. Reads are attributed through the handle `CreateFileW` returned. |

Traces used:

- `run1`: a played session with the `loaddll`, `ddraw`, `dsound` and `d3d`
  trace channels (plus `winmm`/`dinput` and the default warnings),
  3,937,352 lines (`local/run/logs/launch.log`, summary in
  `local/analysis/wine_trace/run1_summary.json`). The 17,580 and 202,038
  figures below come from this log.
- `run2`: a 90-second `+file` run from the title screen
  (`local/analysis/wine_trace/run2_file.log`, 3.6 MB). The run was cut by
  the timeout, so it covers startup and the first screen only.

## Static hypothesis vs observation

| Hypothesis (static) | Observation | |
|---|---|---|
| All engine DLLs load at their preferred bases and are never relocated | `Maze.exe` 00400000, `wdengine` 66200000, `ObjectBundle` 65A00000, `Sound` 65400000, `webdriver` 67000000, `actorobject` 66D00000, `dx7drv` 66B00000, `dx5drv` 66A00000, all `native` | [C] |
| Rendering is DirectDraw/Direct3D 7 | 202,038 `d3d_device7_*` and 17,580 `ddraw7_*` lines; **zero** `d3d_device1/2/3` lines | [C] |
| Both `dx5drv` and `dx7drv` are driver candidates | `Dx5Drv.dll` is loaded, unloaded and loaded again but no device traffic goes through the older interfaces; `Dx7Drv.dll` is the one used | [C load, P role] |
| The fixed-function pipeline is used | Top calls: `SetTransform` 54,905, `SetRenderState` 34,618, `SetTextureStageState` 24,089, `LightEnable` 19,470, `DrawIndexedPrimitiveVB` 18,460, `SetMaterial` 13,008, `SetLight` 9,735 | [C] |
| `Sound.dll` uses DirectSound | `dsound` channel 57,048 lines, 11 `CreateSoundBuffer` calls, software mixing (`DSOUND_MixOne`...); `winmm` only `mixerGetNumDevs`/`mixerClose`; no waveOut traffic | [C] |
| Audio decoding needs ACM codecs | `msacm32` plus `imaadp32`, `msadp32`, `msg711`, `l3codeca`, `msgsm32` loaded after dsound; whether the game decodes through them is not shown | [C load, U use] |
| DirectInput may be used | `dinput.dll` loads and only `DllMain` runs; input arrives as window messages | [C for this run] |
| ATL hosts the control | Wine's `atl.dll` logs stubs for `OleClientSite_ShowObject`, `OleInPlaceFrame_SetActiveObject`, `AtlAxWinInit` ("semi-stub"); the control still works | [C] |
| CLSID `{a62fa99e-922e-4eca-a1d9-b54ef294a3cc}` is optional | `class ... not registered` three times; the game keeps running (OPEN_QUESTIONS 17) | [C] |
| Other WebDriver files are consulted at startup | `WebDriver\wdcaps.ded` opened, 4 reads, 14,256 bytes; `WebDriver\WTDebug.ini` open **fails** | [C] |
| `scripts\prodinfo.dat` is needed (OPEN_QUESTIONS 18) | Open fails (not found) and the game continues | [C] |
| `settings` is read (OPEN_QUESTIONS 20) | Opens successfully, one read returns 0 bytes (the shipped file is empty) and the game continues | [C] |
| Level data are loaded eagerly | 49 `.pxexp` scene files opened at startup, **one read per file** (187,742 bytes in total, average 3.8 KB) | [C] |

## File access summary (`run2`, startup + title screen)

104 distinct game files opened [C]; reads are attributed per file:

| Ext | Files | Reads | Bytes | Remarks |
|---|---:|---:|---:|---|
| `.pxexp` | 49 | 49 | 187,742 | whole file in a single request |
| `.wpg` | 27 | 45 | 81,639 | UI, particles, font atlas |
| `.wsad` | 4 | 4 | 113,874 | |
| `.wsgo` | 3 | 3 | 37,759 | |
| `.wsbm` | 7 | 7 | 19,731 | |
| `.wsmo` | 2 | 2 | 7,308 | |
| `.wjp` | 2 | 2 | 67,746 | |
| `.pak` | 1 | 1 | 5,420 | |
| `.wtxt` | 1 | 1 | 649 | `levels.wtxt` |
| `.dat` | 1 | 1 | 812 | `media\font\font.dat` |
| `.ded` | 1 | 4 | 14,256 | `wdcaps.ded` |
| `.wav` | 2 | 70 | 55,664 | |
| `.ogg` | 1 | 4,128 | 16,891,691 | streamed in 4 KB reads (music) |

11 files were opened more than once. Failed opens: `webdriver\wtdebug.ini`,
`scripts\prodinfo.dat`.

What this says about the `WLD3` containers (a structural observation only;
no payload was decoded or read by these tools):

- Every `WLD3.*` asset type (`.pxexp`, `.wpg`, `.wsbm`, `.wsad`, `.wsgo`,
  `.wsmo`, `.wjp`, `.pak`, `.wtxt`) is read with very few `ReadFile`
  calls, mostly one request for the whole file. The reader
  (`webdriver.dll` `6702d3ec`) is therefore a load-whole-file-then-parse
  design, not a seekable archive reader [C for the I/O pattern, P for the
  design inference]. Any native loader can start by reading whole files.
- Only the music `.ogg` is streamed.
- Which `WLD3` kinds are loaded lazily (`.wsbm`, `.wsgo`, `.wsmo`) is
  incomplete in `run2`: levels were not entered [U].

## Graphics and audio backend chain [C]

```
Maze.exe -> webdriver.dll -> wdengine.dll -> dx7drv.dll -> ddraw.dll(7)
         -> wined3d -> opengl32 -> Apple GL        (Wine-specific)
Sound.dll -> dsound.dll -> winecoreaudio.drv       (Wine-specific)
```

Initialization order seen in the load log: ole32, `Maze.exe`, oleaut32,
atl, winmm, msacm32, winemac.drv, dinput, then `wdengine`, `actorobject`,
`ObjectBundle`, `webdriver`, `Sound`, opengl32/wined3d/ddraw, `dx7drv`,
`winecoreaudio`/`dsound`, `dx5drv`, the ACM codecs.

## Warnings worth tracking (Wine-side unless noted)

- `Box (0,0,0)-(N,0,0) is invalid` 1,075 times each for about a dozen
  sizes, plus 9,230 `Map box is invalid`: the engine locks sizeable
  buffers with a degenerate box or none. Wine tolerates it; whether the
  real DirectX does is [U] and matters for native D3D back ends.
- `GL_INVALID_FRAMEBUFFER_OPERATION` from `glClear` 29 times and a failed
  OpenGL 4.4 context with fallback (23): Wine/driver behaviour, not the game.
- `DSOUND_PerformMix` buffer underrun twice; `ca_channel_layout...`
  unhandled channel 5 times: Wine audio.

## What was not measurable here

- **Interface use.** The `IWT*` calls are plain vtable calls inside
  processes, so none of these channels shows which methods run. Wine's
  `+relay` is excluded by the project rules and would be impractical.
  A feasible next step is an in-process hook or a typed call-site pass
  (see `docs/COM_INTERFACES.md`) [U].
- `Maze.wtgc` and `wtap.dll`: neither name appears in either trace, so
  they were not loaded or opened in these runs (the protection layer is
  out of scope; other play paths are [U]).
- Credits crash (OPEN_QUESTIONS 20): not reproduced in either trace.
