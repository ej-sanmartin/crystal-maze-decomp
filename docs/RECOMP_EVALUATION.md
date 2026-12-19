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
python3 tools/recomp/regress.py --refresh     # regenerate Wine references
```

Lift and build one app (options go before the positionals):

```sh
python3 tools/recomp/cmr_recomp.py lift \
  --module local/synth/synth_geo.dll --module local/synth/synth_io.dll \
  --libs recomp_d3d7,recomp_dsound --manifest local/synth/synth.manifest \
  synth local/synth/synth.exe
python3 tools/recomp/cmr_recomp.py build synth
python3 tools/recomp/cmr_recomp.py diff synth --reference local/synth/wine_all.txt
```

The Wine reference runs and the GPU/audio host need to run outside the
agent sandbox. `setup` runs the upstream tests: **16/16 pass** on arm64 [C]. The upstream
CPU-comparison tests are x86-64-only, so arm64 integer and x87 semantics
were not validated upstream [C]; this harness does it.

## 3. What was changed in x86recomp

Two patches, kept out of the pinned clone and applied by `setup`
(`tools/recomp/patches/`, regenerate with `git add -N` then `git diff`):

- `0001-cmr-mmx-div-fault-catch.patch`: (a) MMX instructions were not
  lifted: `src/runtime/mmx.h` implements them aliased onto the x87 stack
  (tag word and `EMMS` included) and the lifter emits them; (b) `#DE`
  (divide by zero and `INT_MIN / -1`) was fatal; it now dispatches
  `0xC0000094` to the guest SEH chain; (c) hardware faults (null read or
  write) could not reach guest handlers on arm64 because clang infers
  `nounwind` for call-free functions, dropping the call from the caller's
  call-site table. Lifted functions that use try/catch now route loads,
  stores and calls through `noinline` accessors that begin with a
  never-taken `LIFT_MAY_UNWIND` call.
- `0002-cmr-ddraw-rt-readback-dsound-ordinal.patch`: `Lock` on a
  render-target texture reads the GPU target back; `CreateDevice` on an
  offscreen surface fails explicitly instead of drawing to the window;
  `GetProcAddress` by ordinal works for HLE exports (`dsound` ordinal 11)
  and `LoadLibrary("dsound.dll")` resolves.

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
- `regress.py` runs every suite, and also the two failing repro suites
  (`synth_stage0`, `synth_offscreen`) with `expect_fail`, so a fix shows
  up as a change.

## 5. Fixtures

All built with `zig cc -target x86-windows-gnu -mcpu=pentium_mmx`,
freestanding, relocations stripped, fixed bases (exe `0x400000`, DLLs
`0x10000000`, `0x10100000`) to match the situation of `Maze.exe`.

| Suite | Source | Covers |
|---|---|---|
| `fixall` | the 17 earlier lift fixtures | 251 records; the baseline of Ghidra and RetDec runs |
| `regfix` | `experiments/recomp_fixtures/` | abs guest addresses, guest-to-host translation (mem), pointer aliasing, function pointers, indirect calls, virtual dispatch, COM, x87 precision/rounding/transcendentals, MMX, SEH, cross-module callbacks: 3699 records |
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
| `regfix` | 3699 | 3688 | 4 | 7 | 0 | 0 |
| `synth` (all groups) | 124 | 124 | 0 | 0 | 0 | 0 |
| `synth_stage0` (repro) | 36 | 25 | 0 | 0 | 11 | 0 |
| `synth_offscreen` (repro) | 36 | 7 | 0 | 0 | 1 | 28 |

Baselines on the same 17 fixtures (`NATIVE_FEASIBILITY.md` §2a): Ghidra
and RetDec lifts reproduced at most 8 of 17 kernels exactly, with silent
wrong results. x86recomp: 17 of 17 kernels, 251 of 251 records.

The 4 close and 7 known are the declared divergences listed in
`known_divergences.json`: x87 transcendental last-bit differences (the
reference is Rosetta 2, not an x87), two MMX cases where Rosetta does not
alias MMX onto the x87 stack, and five `ExceptionAddress` differences.
A real x87 or Windows reference would be needed to adjudicate [U].
