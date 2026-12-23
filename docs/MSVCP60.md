# msvcp60 (MSVC 6 C++ library)

How the lifted runtime answers `Maze.exe`'s `msvcp60.dll` imports: by lifting
Wine's `msvcp60.dll` locally, as an opt-in research workflow. The game
diagnostic (`cmr_game.py`) uses the same DLL.

## Demand [C]

`Maze.exe` imports 52 names at 934 call sites, about 900 of them
`std::basic_string<char>`. The rest are `_Xlen`/`_Xran`, one stringstream
use, and data (`npos`, vtables). Source: `local/census/priority.json`.

An own HLE would mean reproducing the MSVC 6 layouts in about 50 handlers.
Aliasing the names to host `std::` types is not possible (different ABI).
Lifting Wine's `msvcrt.dll` as well was tried and rejected (unsupported
instructions, calling-convention conflicts), so msvcrt stays an HLE.

## Run it

```sh
python3 tools/launch/cmr_launch.py setup-runtime   # pinned Wine, once
python3 tools/recomp/regress.py --rebuild msvcp60  # build, lift, compare
python3 tools/recomp/regress.py --refresh msvcp60  # retake Wine reference
```

The suite runs only when named. Sources: `experiments/recomp_msvcp60/`
(our code); reference: `tests/references/msvcp60.txt` (Wine's output for
our program).

## Demonstrated ABI [C]

30 of 30 records match Wine. `{pad[4], ptr, len, res}` strings with
thiscall members:

| Behaviour | Exercised |
| --- | --- |
| Lifetime | constructor, copy, destructor, `assign` |
| Content | `append` (both forms), `operator+`, `substr`, `c_str` |
| Search | `find` (hit, miss), `compare` |
| Copy on write | a copy shares storage; `erase` on it keeps the source |
| Growth | 300 appends, reallocation, content hash |
| Cross-module | DLL constructs, exe shares and grows, DLL destroys |
| Exceptions | `at(100)` throws through `_Xran`; caught by base reference, `what()` read, execution continues |
| Streams | `ostringstream`, `operator<<(int)`, `str()`, destructor |

The msvcrt calls this needed are generic HLE (patch 0040).

## Not demonstrated [U]

- Behaviour with the DLL the game shipped against. It is a system DLL that
  the archive does not contain, so Wine's matching is evidence, not proof.
- The exact stream classes the game uses (`basic_stringstream`, input),
  `_Xlen`, and non-"C" locales.
- Threads sharing strings, and the locale lock.

## Provenance and distribution

- Binary: `lib/wine/i386-windows/msvcp60.dll` from the Sikarugir CrossOver
  24.0.7 engine (wine-9.0). The archive hash is pinned in
  `tools/launch/macos.py`, the DLL hash in
  `experiments/recomp_msvcp60/build.py`.
- License: Wine is LGPL-2.1-or-later. The repository holds no Wine code: the
  DLL and the C++ lifted from it stay under gitignored `local/`.
- Open: whether an application bundle may include the lifted module, and on
  what LGPL terms (source offer, relinking). Nothing distributable includes
  it today, and `CMRNative.app` does not use it.
