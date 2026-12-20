# Native macOS application (CMRNative)

A native arm64 `.app` that runs the **synthetic** multi-module Win32
application (`experiments/recomp_synth`) through the x86recomp runtime:
lifted guest code, no Wine, no Rosetta, no JIT, no x86 interpreter. It is
the build target for generic compatibility work. It is **not** the game:
nothing of *Crystal Maze* runs in it, and `wtap.dll` and the `WLD3`
payloads are out of scope. The Wine launcher (`tools/launch`) is unchanged.

## Build and run

```sh
python3 tools/native/cmr_native.py build [--config Debug|Release] [--track-eip]
python3 tools/native/cmr_native.py run   [--config Debug|Release] [--open]
```

Output: `local/build/native/<Config>/CMRNative.app` (Release is the
default; dSYMs in `local/build/native/<Config>/symbols/`). `build` is
incremental: the guest images are rebuilt and re-lifted only when their
sources, the lifter or `--track-eip` change; CMake/Ninja does the rest.
`--open` launches through Finder (`open`), as double-clicking does.

Other commands: `verify` (arm64, `@rpath`/bundle dependencies, signature),
`test` (18-check smoke suite), `symbolicate <crash>`, `lldb`.

Direct launch: `local/build/native/Release/CMRNative.app/Contents/MacOS/cmr-native`.

## What you see

A window with a textured, spinning cube (guest-generated geometry, texture
and sound; rendered through the HLE DirectDraw 7 / Direct3D 7 layer onto
SDL_GPU/Metal) and a short synthesized tone through DirectSound. It runs
about 60 fps; close the window to exit (`--frames N` exits after N).
Groups (`run --group`): `demo` (default), `core`, `gfx`, `audio`, `cxx`,
`all`, and the failure probes `unimplemented`, `unhandled`, `cxxfatal`.

## Diagnostics

`run --diag` (or `--preflight`, which stops before the guest's entry point)
prints the report; every launch also writes it. Logs persist in
`~/Library/Logs/CMRNative/`: `latest.log`, `last-run.json`,
`last-report.txt`, one log per launch, `crashes/`.

The report lists: initialization stages (`app.start` ... `runtime.dispatch`,
`runtime.entry`, `window.created`, `gfx.device`, `gfx.backbuffer`,
`audio.device`, `guest.exit`) with the last completed one; loaded guest
modules and runtime libraries; per-DLL handler counts and what the run
actually called; **missing** APIs (fatal when called), **placeholders**
(`STUB`/`PARTIAL`, not counted as working), unsupported-functionality
warnings; termination reason; frame time and memory. The census block
(static requirements of the commercial game) is labelled *not
demonstrated* and kept apart from what the run demonstrated.

Failures are explicit: an unimplemented import is fatal and names
`dll!function`; an unhandled guest exception, SIGSEGV/SIGBUS or uncaught
C++ exception writes a crash report (`crashes/`) with the stage reached.
`symbolicate` resolves host frames with `atos` and the dSYMs. `--track-eip`
lifts with the faulting-EIP instrumentation of patch 0011 (one store per
memory instruction); its effect on the native crash report is [U] (only the
SEH fixtures are verified).

## Debugging workflow

- Incremental: edit runtime or HLE code, `build`, `test`.
- `cmr_native.py lldb` starts LLDB on the Debug build with
  `tools/native/lldbinit` (SIGSEGV/SIGBUS are passed to the app, because
  guest memory faults are expected input to the runtime's handler).
  Break on `recomp::FatalF` to stop at a named failure.
- Every fixed failure gets a record in a fixture group and, if it changes
  the framework, a patch plus `tools/recomp/patches/tests.json` entry
  (`python3 tools/recomp/regress.py --rebuild --patches`).
- Performance is secondary; the report shows frame time and RSS only.

## Initialization stages demonstrated (Release, this machine)

All of `app.*`, `runtime.*`, `window.created`, `gfx.device`,
`gfx.backbuffer`, `audio.device` and `guest.exit` complete for the demo
group; `--preflight` stops at `runtime.dispatch` by design.

## Generic compatibility added in Sprint 3 (each diffed against Wine)

| Area | Evidence |
|---|---|
| 32-bit MSVC C++ EH (`__CxxFrameHandler`, `_CxxThrowException`, typed catch, unwinding, nesting, rethrow, cross-module, SEH interplay) | `cxx_*`, 22 records |
| advapi32 registry enumeration/delete, kernel32 profile files, ole32 GUID strings/`CoTaskMemRealloc`, `lstrlenW`, user32 `CharNextA`/`CharLowerBuffA`/`UnionRect` | `ini_*`, `reg_*`, ... 65 records |
| msvcrt memory/string/integer functions, `_initterm`, `_control87`/`_controlfp` (C locale, not aliased to the UCRT) | 74 records |
| `IDirectDrawClipper` and surface `Set/GetClipper` (was a stub returning success) | `ddc_*`, `dds_*`, 52 records |

## Unresolved (generic runtime)

- DirectDraw v1 is implemented (patch 0021, 96 Wine-exact `dd1_*`
  records); anything outside those records is fatal and named [C].
- Clipper bound to a window (`SetHWnd`): `GetClipList` and
  `IsClipListChanged` report `DDERR_UNSUPPORTED` (the window's visible
  region is not modelled) [C].
- C++ EH gaps: a `try` inside a catch handler of the same frame, pointer
  conversions in matching, exception specifications, `/EHa` translation,
  `terminate` handlers. See `docs/OPEN_QUESTIONS.md`.
- msvcrt: broad since Sprint 4 (startup, exit, math, stdio, strings, files;
  patches 0027-0033). Gaps: wide-character `printf`, locale beyond "C",
  `__setusermatherr` handlers (never called), `_tzset` (no-op). `msvcp60`
  has no HLE; reuse of Wine's is measured in `docs/MSVCP60.md` [U].
- Registry keeps lower-case names and sorts enumeration by name; Windows
  keeps the case and lists values in creation order [C].
- Direct3D 7 vertex-buffer synchronization, DirectSound lock/playback and
  windowed/offscreen paths are covered by the synthetic records only.
- The census still lists P0 gaps in kernel32/user32/gdi32/winmm/ole32 that
  the synthetic workload never calls (`docs/COMPAT_CENSUS.md`).

## Troubleshooting

If `test` or `run` hangs after an app was killed, macOS shows a hidden
"reopen windows" prompt. Disable it with
`defaults write dev.cmr.native ApplePersistenceIgnoreState YES`.
