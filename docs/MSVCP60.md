# msvcp60 (MSVC 6 C++ library): architecture and cost

Question (Sprint 4, phase 6): how should the lifted runtime answer
`Maze.exe`'s `msvcp60.dll` imports? Measured, not assumed.

## Demand [C]

`Maze.exe` imports 52 `msvcp60.dll` names at 934 call sites, about 900 of
them `std::basic_string<char>` (dtor 311, ctor 163, `_Tidy` 149, `_Grow` 60,
`assign` 79, copy ctor 34, `_Eos` 32, `erase`, `c_str`, `substr`, `find`,
`compare`, `operator+`). The rest: `_Xlen`/`_Xran`, one stringstream use
(`basic_stringbuf`, `basic_ostream`, `basic_istream`, `basic_ios`,
`basic_iostream`, `locale` dtors, `operator<<(int)`, `str()`), and data
(`npos`, vtables). Source: `local/census/priority.json`.

## Options

1. **Own HLE of the ABI.** Each mangled name is an MSVC 6 layout (the
   string is `{pad[4], ptr, len, res}`, thiscall, a ref-counted COW
   scheme, `_Freeze`/`_Split`). About 50 handlers, each differential-tested.
   Cost: high; risk: layout drift. Aliasing these names to host `std::`
   functions is **forbidden** (incompatible ABI) and was not done.
2. **Lift Wine's `msvcp60.dll`** as a second module (`--module`), like the
   game's own DLLs. Wine's source is LGPL, so the binary stays under gitignored
   `local/` and is not committed; our patches only add generic HLE.

## Experiment (option 2) [C]

Scratch probe `local/p60/p60.c` (not committed, depends on the Wine
binary), original code: loads `msvcp60.dll`, calls string members through
thiscall, prints records. Reference: the same exe under Wine.

- Wine i386 `msvcp60.dll`: 2255 exports; imports 66 msvcrt + 36 kernel32
  names, of which 34 + 19 had no HLE before this sprint.
- Lift: 2247 functions, 85,977 to 95,466 instructions (the count depends on
  the probe's roots), about 1 s. Unimplemented sites: 5 to 6, all `tzcnt`.
- Native run needed only three new handlers (patch 0034):
  `kernel32!InitializeCriticalSectionEx`, `IsBadStringPtrA/W`,
  `msvcrt!__iob_func`. `ntdll!__wine_dbg_*` and `msvcrt!_set_new_handler`
  resolve to NULL via `GetProcAddress` and the DLL tolerates that.
- Result: 20 of 20 records exact against Wine: ctor, `append`, `find`
  (hit, miss), `substr`, `compare`, `erase`, `assign`, copy ctor, `c_str`,
  a 42-char (heap) string, `operator+`, dtor.

## Not covered [U]

- Exceptions thrown inside msvcp60 (`_Xlen`, `_Xran` via
  `_CxxThrowException`) and caught by guest code.
- stringstream/iostream/locale paths (only 1 call site each); the DLL's
  static initialisers ran in DllMain without error, little else is known.
- Behaviour with the *game's* copy of `msvcp60.dll`: it is the system DLL
  of the original install, not shipped in the archive [U]; Wine's has a
  different build, so matching ABI is evidence, not proof.
- Threads and the locale lock under concurrent use.

## Wine msvcrt reuse was rejected [C]

Lifting Wine's `msvcrt.dll` (341k instructions) hits `movddup` (7 sites),
`pshufb` (6) and `fisttp` (2) with no lifter support, `DebugInfo` NULL
critical sections, and `__wine_dbg_*` calling-convention conflicts. So
msvcrt stays an HLE (patches 0027-0033) and only msvcp60 is a reuse
candidate.

## Recommendation (needs a user decision)

Reuse Wine's `msvcp60.dll`, lifted locally (option 2). It covers the whole
import list for three small generic handlers. Open points before using it:
(a) licensing: ship only a build/lift script, never the DLL; (b) the native
`.app` would need the lifted module bundled, so a user-supplied or
user-built copy is required; (c) EH across the boundary is untested.
If bundling is unacceptable, implement the ~15 hot string names first
(covers about 900 call sites) with Wine-diffed records.
