# Static recompilation: findings, blockers, recommendation

Companion of `RECOMP_EVALUATION.md` (tools, fixtures, numbers). Tags:
**[C]** measured here, **[P]** probable, **[U]** not tested. Everything
below concerns synthetic fixtures. Nothing was lifted from or run against
`Maze.exe` or any engine DLL.

## 1. Classified failures (minimal repros)

| # | Class | Observation | Repro | Status |
|---|---|---|---|---|
| 1 | unsupported instruction | MMX not lifted (unimplemented site) | `regfix` group `mmx`, 2816 records | **Fixed** (patch 0001); 2814 exact, 2 reference-unreliable |
| 2 | exception handling | `#DE` (div by zero, `INT_MIN/-1`) was fatal, not delivered to the guest SEH chain | `seh_div_*` | **Fixed** (0001) |
| 3 | exception handling | Hardware fault (null read/write) skipped guest handlers on arm64: clang `nounwind` inference plus uncovered trapping accesses | `seh_av_read`, `seh_av_write` | **Fixed** (0001) |
| 4 | exception handling | `ExceptionAddress` of a hardware fault is 0; of `RaiseException` it is the guest return address, not a KERNELBASE address | `seh_*` input 5 | Open, declared known; guest code that reads it differs |
| 5 | exception handling | A handler that returns "continue" after `#DE` (re-execute) is unsupported: explicit fatal error | by reading `RaiseDivideError` | Open; explicit, not silent |
| 6 | Win32 API coverage | `GetProcAddress` by ordinal returned NULL for HLE modules; `LoadLibrary("dsound.dll")` failed | `synth` group `audio` | **Fixed** (0002); 17/17 |
| 7 | graphics compatibility | `Lock` on a render-to-texture surface returned zeros (GPU target never read back) | `synth` group `gfx` | **Fixed** (0002); 36/36 |
| 8 | graphics compatibility | D3D7 device on an offscreen `3DDEVICE` surface drew into the window back buffer: silently no render | `synth_offscreen` | Now an explicit error (`DDERR_UNSUPPORTED` plus warning); rendering to it is **unsupported** |
| 9 | graphics compatibility | Untextured draw with default stage state (stage 0 `MODULATE`, no texture) renders black; Wine renders the vertex colour | `synth_stage0` (11 of 36 records) | Open. Upstream samples an absent texture as (0,0,0,1). Which one matches real D3D7 is **[U]** |
| 10 | reference quality | Rosetta 2 gives non-architectural x87 last-bit results, no MMX/x87 aliasing, wrong FNSTENV tag after MMX | `regfix` `x87_*`, `mmx_*` | Declared in `known_divergences.json` |
| 11 | address translation / calling convention / control-flow recovery / PE loading | No failures in absolute addresses (31), guest-to-host memory (19), aliasing (8), function pointers (19), virtual dispatch (6), COM (5), cross-module callbacks (21), three PE images with fixed bases | `regfix`, `synth` | None found **[C]** for these fixtures |

Hazards found in passing: upstream's own CPU tests run on x86-64 only;
`bound_rt` in patch 0002 is compared by pointer and not cleared when a
surface is freed (a stale match after address reuse is possible [P]).

Failure classes with no instance found: PE loading, control-flow recovery
(0 unresolved jump tables, 0 unimplemented sites in 3756 lifted
instructions), calling convention (stdcall, cdecl, thiscall via COM, all
exact).

## 2. Documented blockers vs measurements

Rows follow `NATIVE_FEASIBILITY.md` §5. "Resolved" means resolved on
synthetic fixtures only.

| Blocker | Status | Evidence |
|---|---|---|
| PE32 cannot enter an arm64 address space | **Experimentally resolved** | 4 GiB guest arena, base + 32-bit offset on every access; 3 images at fixed bases run natively |
| Stripped relocations / absolute VAs | **Experimentally resolved** | `abs` 31/31, exe at `0x400000` without relocs |
| Data layout and memory (aliasing, typing) | **Experimentally resolved** | The model is untyped guest memory, so typing is not needed; `mem`, `alias` 27/27 |
| Virtual dispatch and unnamed COM methods | **Partially resolved** | Indirect calls through guest vtables exact (`virt`, `com`, `synth`). Call-site naming is not needed to run, still needed to understand `Maze.exe` [U] |
| x87 in game and engine | **Partially resolved** | 732 x87 records: 728 exact, 4 within 1 ulp of a Rosetta reference. Real x87 reference [U]; 21k x87 sites in `wdengine` are untested |
| MMX in `Maze.exe` audio | **Partially resolved** | Lifted and aliased; 2816 records. Whether the live mixer uses MMX is still [U] |
| MSVC EH (`fs:[0]`, `FuncInfo`) | **Partially resolved** | Frame chain, unwind, handler dispatch, `#DE`, AV all exact. `FuncInfo` C++ EH (`_CxxFrameHandler`) was not exercised [U] |
| DirectDraw / D3D7, DirectSound, COM, ATL | **Partially resolved** | HLE exists; the synthetic app renders and plays correctly after two fixes. Gaps 8 and 9 above. ATL, DirectInput [U] |
| Cross-module callbacks and dynamic loading | **Experimentally resolved** | `xmod` 21/21, `LoadLibrary`/`GetProcAddress` of lifted DLLs |
| Original engine DLLs under HLE (`dx7drv`, `wdengine`) | **Still untested** | The engine runs its own D3D7 driver DLL; whether that path, not the HLE ddraw, would be used is [U] |
| `WLD3.*` payload | **Dependent on proprietary data** | Out of scope by rule; not touched |
| Encrypted `wtap.dll` | **Still untested; out of scope** | Required on the play path [U]. No bypass was attempted |
| This engine vs Genesis3D | **Not applicable** | Unchanged |
| Native without any x86 execution | **Demonstrated** for the synthetic app | `file`: Mach-O arm64; `otool -L`: no Wine/Rosetta libraries; the code is clang-compiled lifted C++ |

Nothing was found that is **demonstrably unsupported** except rendering
to an offscreen-plain D3D7 target (#8) and re-executing after a handled
`#DE` (#5), both explicit errors.

## 3. Revised assessment

Strategy C ("lift to arm64") in `NATIVE_FEASIBILITY.md` §6 was
"not shown feasible; hard parts are data layout and memory" for
Ghidra/RetDec output. With x86recomp it is **shown feasible on
synthetic fixtures covering every category that failed before** (absolute
data, virtual dispatch, x87, MMX, SEH), because the design puts guest
memory behind a base-plus-offset arena and treats the OS as HLE. Two
caveats: the translated code runs on an HLE of the Windows API, not
on the original `ddraw`/`dsound`; and the engine's size (≈2300 to 3000
functions per image, 21k x87 sites) has not been tried. Strategy E (x86
under a native host) is not needed if C holds for the real images.

## 4. Recommendation for the next milestone

1. **Coverage census without running anything.** Lift the unpacked
   `Maze.exe` and the engine DLLs to C++ in `local/` only (no execution, no
   asset access, nothing committed) and report: unimplemented instruction
   sites, unresolved indirect jumps, and imports with no HLE entry. This
   needs the user's approval to run the lifter on game images, so it was
   not done. Expected blockers [P]: `wtap.dll` (encrypted, outside the rules),
   `CoCreateInstance` of the WebDriver class, ATL, DirectInput.
2. **Close the D3D7 questions (#8, #9)** with a Windows or Wine
   reference for stage 0 without a texture, and decide whether to
   support offscreen 3D targets (upstream-compatible change, small).
3. **Exception completeness:** `_CxxFrameHandler` C++ EH fixture and the
   `ExceptionAddress` fields (#4), since MSVC EH is used by the game.
4. **Real x87 reference** (a Windows x86 run by the user, issue #4) to
   replace Rosetta for the 11 declared divergences.
5. Upstream the two patches as separate pull requests once the user
   approves; no commit or push has been made.

Not recommended: a new translator, or further work on Ghidra/RetDec
lifts, until step 1 shows what the real images need.
