# Source port roadmap

Where the project is, the architecture it should move toward, and what each
step needs. Assessment of 2026-12-24; estimates are one engineer's and are
uncertain. Tags: **[C]** confirmed, **[P]** probable, **[U]** unknown.
This is planning only: no game source has been or is being reconstructed.

## Where it is

A static recompilation: `Maze.exe` and its engine DLLs are lifted to C++
from the user's files and linked with a compatibility runtime (x86recomp
plus our patches). The lifted C++ is machine translation. It is not
maintainable source, it cannot be committed, and cleaning it up would still
produce a derivative of the game, not a source port.

## Source inventory

Tracked, newline counts (2026-12-24, 345 files):

| Area | Files | Lines |
| --- | ---: | ---: |
| `tools/` (without patches) | 67 | 8,214 |
| Test and fixture guests (`experiments/recomp_*`, `lift_fixtures`) | 96 | 10,425 |
| Other `experiments/` (app, host, viewer, core) | 40 | 3,144 |
| `tests/` Python | 10 | 1,222 |
| `docs/` | 27 | 3,135 |
| x86recomp patches (86, with `tests.json`, `LICENSE`) | 88 | 18,085 |
| Wine reference records of our fixtures | 7 | 6,924 |

- Patches change 91 upstream files: +9,632 / -974 lines. They name no game.
- Third party, not tracked: x86recomp (MIT), Zydis, SoftFloat, CORE-MATH,
  SDL3, FFmpeg (GPL build), glslang, SPIRV-Cross; viewer: bgfx, GLM, ImGui.
- Proprietary, local only: the install (about 15 MB), 3.4 million lines of
  generated C++ (about 100 MB), the built game, Ghidra project.

Reusable without the game: the runtime, lifter, fixtures, host templates,
binary inspection tools. Needs the user's files: `game_host`, `cmr_game.py`,
`cmr_app.py` outputs and the generated code.

## Assumptions the code makes

- Guest: 32-bit x86 PE images, little-endian, 4 KiB pages, x87 with 80-bit
  precision (emulated by SoftFloat). [C]
- Host: 64-bit; one 4 GiB guest address window; 16 KiB pages handled;
  arm64 memory ordering is weaker than x86 and only `lock`/`xchg` are
  sequentially consistent. [C]
- macOS: fault decoding, Mach timers, Mach-O tooling, `otool` and
  `codesign` in bundling. POSIX: `mmap`, signals, `ucontext` stacks,
  pthreads. [C]
- Compiler: clang (or GCC-compatible builtins, `__int128`,
  `-fnon-call-exceptions`). MSVC `cl` cannot build it. [P]
- Game code assumes one processor; `one_guest_thread` restores that. [P]

## Target architecture

Move by stages; do not restructure before the runtime is stable.

```
src/
  runtime/        loader, dispatch, Win32 personality (today: the clone)
  platform/{macos,linux,windows}/   memory, faults, threads, paths, reports
  graphics/ audio/ input/ filesystem/ configuration/ accessibility/
apps/
  crystal_maze/   game_host, module list, bundle metadata
  cmr_native/     synthetic sample
tools/{recompilation,build,validation,analysis}/
tests/{unit,integration,regression,fixtures}/
docs/   third_party/   local/ (ignored)
```

1. Replace the 86-patch series with a fork of x86recomp held as a submodule.
   Patches stay reviewable as commits, and per-commit tests stay.
2. Move `game_host` and `native_app` from `experiments/` to `apps/`.
3. Give the platform one interface: reserve/commit memory, fault handler,
   guest stacks, threads, case-insensitive files, crash report.
4. One root CMake project with presets per platform. Lifting stays a first
   stage (`cmr_game.py`) because the game targets exist only afterwards.

Already good boundaries: the graphics device (`gfx::Device`), `GameConfig`,
the HLE registry, the per-app save overlay. Missing: a platform interface,
a documented extension point, a single build entry. Candidate removals: the
LLVM demangler requirement (only `dbghelp` uses it) and, if the game proves
not to need it, FFmpeg. [U]

Standalone upstream candidates: the generic runtime fixes (CRT flush at
exit, render-target restore, guest turns, ShellExecute policy hook).
Nothing has been sent upstream.

## Portability

One compile-only check (zig clang, no link, no run): x86-64 and arm64 Linux
108/109 runtime and lifter files; x86-64 Windows 94/109.

| | macOS arm64 | Linux x86-64 | Windows x86-64 |
| --- | --- | --- | --- |
| Build today | works [C] | never configured [U] | none [C] |
| Compiler | Apple clang | clang | clang-cl or mingw [P] |
| To write | nothing | diagnostics, packaging, DLL source | memory, faults, stacks, threads, files, sockets, CMake exports |
| Main risk | clean-machine reproduction | Vulkan path, signal unwinding | faults and C++ unwinding |
| Tests | regress, smoke, stress | ctest, `regress.py` | same, on real hardware |
| Effort | 2-5 days left | 5-12 days | 20-45 days |

Effort means "synthetic suites pass and the game reaches level 1". One CMake
project is feasible for all three. [P] A cross build needs a host-built
lifter. On Windows the original game may run as is (WoW64); untested. [U]

Next verifiable fixes on a Mac: `localtime_r`/`setenv`/`st_atim` shims and
the `environ` name clash (Windows compile), optional LLVM, `brew --prefix`
in place of `/opt/homebrew`, an arm64 Linux fault-context branch.

## Roadmap

Complexity: S days, M 1-3 weeks, L 1-3 months, XL longer.
"Rights" says whether permission or original material would change it.

### A. Stable recompiled runtime

| Milestone | Deliverables and acceptance | Size, risk | Rights |
| --- | --- | --- | --- |
| A1 Private app (mostly done) | Bundle runs from Finder; menu, level, save, quit; 200 loads without a crash | S | no |
| A2 Play-through | Every level completed and died in by a person; no crash, listed bugs fixed | M, unknown runtime gaps | no |
| A3 Fidelity | Side by side with Windows for timing, audio, rendering | M, needs Windows hardware | no |
| A4 Clean rebuild | Build from documented steps on a fresh Mac | S | no |

### B. Portable runtime infrastructure (depends on A1)

| Milestone | Deliverables and acceptance | Size, risk | Rights |
| --- | --- | --- | --- |
| B1 Fork and layout | Submodule, `src/`+`apps/`, one CMake; suites unchanged | M | no |
| B2 Platform interface | macOS behind it; suites unchanged | M | no |
| B3 Linux | CI build, `regress.py`, game reaches level 1 | M, GPU path | no |
| B4 Windows | Same on Windows hardware | L, fault model | no |

### C. Source port (only with rights)

| Milestone | Deliverables and acceptance | Size, risk | Rights |
| --- | --- | --- | --- |
| C0 Authorization | Written permission: what may be published, under which license | unknown | decides C |
| C1 With original source | Build it; replace WildTangent's ActiveX host and drivers with SDL; same levels and saves | L; XL without engine source | required |
| C2 Without source | Independent reimplementation reading the user's assets; encoded `WLD3` payloads need permission and a format description | XL, fidelity and format | required |

### D. Optional improvements (after A2; some before C)

Window scaling and resolution choice, key remapping, controller, pause on
focus loss, volume levels, colour and motion options, level statistics,
modding hooks. Each off by default, each behind a setting. Items that change
the game's own logic or assets depend on C.

## If the original source arrives

- **Full game and engine source:** port it directly; the recompilation
  becomes a behaviour oracle (differential runs, captures) and then retires.
- **Game source only:** the engine stays recompiled, or is replaced against
  the interfaces in `docs/COM_INTERFACES.md`. Mixed builds need an ABI
  bridge: plan for it before promising dates.
- **Assets or formats only:** C2 becomes possible; C1 does not.
- Stays valuable in all cases: platform layer, packaging, tests, save and
  settings handling, the behaviour records.

## Remaining effort

A: about 2-6 weeks, mostly play testing. B: about 2-4 months, dominated by
Windows. C: months to more than a year, unknowable before C0 and before
seeing what source exists.
