# Static recompilation frameworks: evaluation

Sprint goal: show that independently authored 32-bit Windows code can be
translated ahead of time into a native arm64 macOS executable that runs
with no Wine, Rosetta, x86 interpreter or JIT. No game code or game asset
was used: every input is a synthetic fixture built in this repository.
Results and classification of failures: `RECOMP_FINDINGS.md`.

Tags: **[C]** measured here, **[P]** probable, **[U]** not tested.
The Wine launcher, Ghidra project and earlier tests were not changed.

## 1. Candidates (inspected in the order given)

Pinned revisions are in `tools/recomp/pins.json`. All clones live in
`local/third_party/recomp/` (gitignored).

| Framework | License | What the code is [C unless noted] | Verdict |
|---|---|---|---|
| x86recomp `1c90fe3` | MIT | PE32 to C++ lifter (Zydis), runtime with a 4 GiB guest arena, 80-bit x87, software SEH, HLE of kernel32/user32/ddraw/d3d7/dsound/mss32/bink over SDL3 + Metal. 16 upstream tests | **Built, tested, used** |
| recomp-toolkit `05392ef` | MIT | Per-game Apple-silicon build tool; `dx/` has `d3d7.cpp`, `d3d8/9.cpp`, `com.cpp`, `bink.cpp`; game-specific config. Not built: its inputs are supported retail games, which the rules forbid using here [P: same family of design as x86recomp] | Inspected only; relevant to D3D7 later |
| Recomp-Framework `71aa9fa` | MIT | `recomp new/build` project generator. 32-bit Windows path is Direct3D 9 only (`win32/`, DXVK or Metal); `mac32/` for 32-bit Mac apps | Inspected only; no DirectDraw/D3D7 |
| M-HT/SR `ac690dd` | MIT (GPL/LGPL dual for GPL projects) | Per-game DOS/Windows recompiler (SRW emits x86/x64/llasm per game, needs hand-made per-game info files) plus game-specific glue. Not a general tool | Not suitable |
| lifting-bits/remill `66c488c` | Apache-2.0 | Instruction-to-LLVM-IR semantics library (needs a driver, no PE loader, no Win32 layer, no memory model beyond what the driver builds) | Not a toolchain; candidate backend only |

Only the README, layout, licenses and source tree of the last four were
read; none was built, so no claims are made about their output quality
[U]. x86recomp was chosen because it is the only candidate that takes a
generic PE32, targets arm64 macOS, and ships DirectDraw 7/D3D7/DirectSound
HLE, the three APIs the engine documented in `COM_INTERFACES.md` uses.

## 2. Reproducing the x86recomp build

Requirements: Apple Silicon, Homebrew `llvm@22` (22.1.8), `cmake`,
`ninja`, `sdl3` 3.4.18, `ffmpeg` 9.0.2, `glslang` 16.7.0, `spirv-cross`
1.4.370.0, and `ziglang` in `local/venv` (fixture compiler). The upstream
CMake also fetches Zydis `a2278f1`, softfloat `5c06db3` and core-math
`74fcd10` (see `pins.json`).

```sh
python3 tools/recomp/cmr_recomp.py setup      # clone, pin, patch, build, ctest
python3 experiments/recomp_fixtures/build.py  # regression fixtures
python3 experiments/recomp_synth/build.py     # synthetic app
python3 tools/recomp/regress.py               # all suites vs references
python3 tools/recomp/regress.py --rebuild     # build images, lift, build host
python3 tools/recomp/regress.py --refresh     # regenerate Wine references
python3 tools/recomp/regress.py --patches     # every patch has a passing test
python3 tools/recomp/compat_report.py         # three-axis report + baseline diff
python3 tools/recomp/windows_bundle.py        # bundle for real Windows
```

Lift and build one app (options go before the positionals):

```sh
python3 tools/recomp/cmr_recomp.py lift \
  --module local/synth/synth_geo.dll --module local/synth/synth_io.dll \
  --libs recomp_d3d7,recomp_dsound --manifest local/synth/synth.manifest \
  synth local/synth/synth.exe
python3 tools/recomp/cmr_recomp.py build synth
python3 tools/recomp/cmr_recomp.py diff synth --reference tests/references/synth.txt
```

The Wine reference runs and the GPU/audio host need to run outside the
agent sandbox. `setup` runs the upstream tests: **16/16 pass** on arm64 [C]. The upstream
CPU-comparison tests are x86-64-only, so arm64 integer and x87 semantics
were not validated upstream [C]; this harness does it.

## 3. What was changed in x86recomp

Eleven patches on a `cmr` branch of the pinned clone, exported by
`cmr_recomp.py export-patches` to `tools/recomp/patches/` and applied by
`setup` with `git am`. `patches/tests.json` maps each to a minimal test
(`regress.py --patches` fails if one has none). Each is independent of the
project tooling and meant to be upstreamable (nothing is pushed):

| # | Patch | Test |
|---|---|---|
| 0001 | lift MMX aliased onto the x87 stack (`mmx.h`, tag word, EMMS) | `mmx_*` |
| 0002 | hardware faults reach guest SEH (`LIFT_MAY_UNWIND`, noinline accessors) | `seh_av_*` |
| 0003 | deliver `#DE` (div by zero, `INT_MIN/-1`) to the SEH chain | `seh_div_*` |
| 0004 | `Lock` on a render-to-texture surface reads the GPU target back | `gfx_px_*` |
| 0005 | `CreateDevice` on a memory-only offscreen surface fails explicitly | `gfx_nocaps_device_fails` |
| 0006 | `GetProcAddress` by ordinal for HLE exports; `dsound.dll` handle | `audio_*` |
| 0007 | D3D7: unbound texture stage passes CURRENT through (opt-in, wined3d rule) | `synth_stage0` |
| 0008 | ddraw: `OFFSCREENPLAIN\|3DDEVICE` surfaces get a GPU render target | `synth_offscreen` |
| 0009 | resume after a handled `#DE` (retry or skip) | `seh_div_retry/skip` |
| 0010 | `RaiseException` reports its own thunk as `ExceptionAddress` | `seh_soft_*` |
| 0011 | `--track-eip`: access violations report the faulting EIP | `seh_av_*` |

The `regfix` suite must be lifted with `--track-eip` (`regress.py
--rebuild` does). Reference for the D3D7 work: recomp-toolkit (MIT) was
read for architecture only; its D3D8 notes cite the same wined3d rule as
0007. Where real-hardware behaviour is unknown the choice follows Wine and
is documented as **[U]** rather than forced.

## 4. Differential harness (`tools/recomp/`)

- Fixtures print `<name> i <input hex> => <result>` records. The
  **reference** is the x86 PE under Wine (Rosetta 2); the **candidate** is
  the native arm64 host (`experiments/recomp_host`, one generic `main`,
  per-app generated code).
- `difftest.py` compares by record and classifies each as exact, close
  (declared tolerance), known (declared divergence), silent-wrong, missing
  or extra. Exit code 1 on silent-wrong, missing or extra. Output:
  `diff.json` and `diff.md` under `local/recomp/<app>/`. A crash is
  classified from its stderr (`classify_failure`).
- `known_divergences.json` is the only place a tolerance may be declared,
  each entry with a category and reason. Unit tests: `tests/test_recomp_difftest.py`.
- Nothing is replaced by a no-op: an unlifted instruction or an HLE
  without an implementation is a fatal error with the address.
- `regress.py` runs every suite (the two former failing repros
  `synth_stage0` and `synth_offscreen` now pass; `expect_fail` remains for
  future repros), so a fix shows
  up as a change.

## 5. Fixtures

All built with `zig cc -target x86-windows-gnu -mcpu=pentium_mmx`,
freestanding, relocations stripped, fixed bases (exe `0x400000`, DLLs
`0x10000000`, `0x10100000`) to match the situation of `Maze.exe`.

| Suite | Source | Covers |
|---|---|---|
| `fixall` | the 17 earlier lift fixtures | 251 records; the baseline of Ghidra and RetDec runs |
| `regfix` | `experiments/recomp_fixtures/` | abs guest addresses, guest-to-host translation (mem), pointer aliasing, function pointers, indirect calls, virtual dispatch, COM, x87 precision/rounding/transcendentals, MMX, SEH, cross-module callbacks, SEH across modules, `#DE` resume: 3727 records |
| `synth` | `experiments/recomp_synth/` | Phase 3 app, below |

## 6. Synthetic app (`experiments/recomp_synth/`)

Original, deterministic. `synth.exe` (PE32) plus `synth_geo.dll` and
`synth_io.dll`, loaded with `LoadLibrary` and bound with `GetProcAddress`;
COM-style stdcall vtables (`IMesh`, `IMeshFactory`); fixed-function
rendering of generated geometry through DirectDraw 7 + Direct3D 7 onto a
texture target with pixel readback; DirectSound 8 playback of a generated
tone with buffer lock/readback hash; file I/O and a config round trip;
x87 `fsin/fcos/fsqrt` geometry; software and hardware (`#DE`, null read)
SEH including a raise inside a callback across modules. Groups:
`core`, `audio`, `gfx`; no argument runs all.

Native binary (`local/build/recomp_host/synth`) [C]:

```
Mach-O 64-bit executable arm64
@rpath/librecomp_{d3d7,dsound,audio,runtime,x87,gfx,image,hlsl}.dylib
/opt/homebrew/opt/{sdl3,ffmpeg}/lib/*.dylib, libc++, libSystem
```

No Wine, Rosetta, JIT or interpreter is linked or started. All guest code
is lifted C++ compiled by clang; the Metal/CoreAudio use is through SDL3.
Graphics and audio are implemented by the runtime's HLE, not by the
original DLLs (this app does not import any).

## 7. Results [C], arm64 vs Wine/Rosetta references

| Suite | Records | Exact | Close | Known | Silent wrong | Missing |
|---|---:|---:|---:|---:|---:|---:|
| `fixall` (17 fixtures) | 251 | 251 | 0 | 0 | 0 | 0 |
| `regfix` | 4314 | 4306 | 4 | 4 | 0 | 0 |
| `interop` (Sprint 4) | 390 | 390 | 0 | 0 | 0 | 0 |
| `synth` (all groups) | 198 | 198 | 0 | 0 | 0 | 0 |
| `synth_stage0` (repro, fixed) | 90 | 90 | 0 | 0 | 0 | 0 |
| `synth_offscreen` (repro, fixed) | 90 | 90 | 0 | 0 | 0 | 0 |

Baselines on the same 17 fixtures (`NATIVE_FEASIBILITY.md` §2a): Ghidra
and RetDec lifts reproduced at most 8 of 17 kernels exactly, with silent
wrong results. x86recomp: 17 of 17 kernels, 251 of 251 records.

The 4 close and 4 known are (the 4th known is `tan(e)`, an FPTAN limit) the declared divergences in
`known_divergences.json`: x87 transcendental last-bit differences (the
reference is Rosetta 2, not an x87) and three MMX cases where Rosetta does
not alias MMX onto the x87 stack or reports a wrong FNSTENV tag; the last
two pin the architectural value with `expect`. The five `ExceptionAddress`
divergences of sprint 1 are fixed. Real-x87 and Windows references are
still [U] until `windows_bundle.py` output has been run on Windows (see
`WINDOWS_VALIDATION.md`; not run yet).

Sprint 4 added 18 patches (0017-0034): import diagnostics, COM and type
libraries, DirectDraw v1, input, sync, watchdog, `HLE_ALIAS` and msvcrt
breadth, each with a Wine-diffed test (`tools/recomp/patches/tests.json`).
See `docs/UPSTREAM_REVIEW.md` (no migration) and `docs/MSVCP60.md`.
