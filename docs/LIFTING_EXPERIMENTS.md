# Static lifting experiments

Measured results from lifting small, independently written x86 fixtures
to C, compiling them for arm64 and x86-64 and comparing against the
original. Tags: **[C]** measured here, **[P]** probable, **[U]** not tested.
Only fixtures were lifted. No game code was lifted, and no decompiler
output is committed.

## Setup (`experiments/lift_fixtures/`, all code original)

- 6 modules, 17 kernels (`fixtures.c`), written for this study:
  1 absolute-address tables and pointer chains, 2 x87, 3 MSVC-style
  calling conventions and 64-bit/float returns, 4 virtual dispatch through
  a vtable in `.data`, 5 an `fs:[0]` exception-frame chain, 6 MMX.
- x86 build: `zig cc -target x86-windows-gnu -mcpu=pentium_mmx`, no CRT, no
  imports, image base `0x10000000`, no relocations (`build.py`). This is
  clang/MinGW codegen, not VC6, so instruction idioms differ from the game
  [P: results show mechanisms, not VC6 coverage].
- Ground truth: the PE32 runner under the existing Wine
  (`run_reference.py` on `tools/analysis/wine_run.py`) and the same C
  compiled natively (`host_arm64`, `host_x86_64`). Agreement [C]:
  15 of 17 kernels bit-identical on all three; `f2_trig` 14/24 exact, max
  2 ulp; `f3_retfloat` 15/16 exact, max 1 ulp. That is the x87 (80-bit
  intermediates) vs SSE/NEON gap, so a lifted result within about 2 ulp
  cannot be called wrong.
- Lifters: RetDec (built from source into `local/third_party`) on per-module
  `fixN.dll`; Ghidra 12.2 decompiler on a PDB-less image
  (`fixall_nopdb.exe`, via `ExportDecompile.java`). Not evaluated: Remill,
  rev.ng, McSema, Rellume or any other lifter [U].
- `lift_shim.c` adapts each lifted function to the fixture API
  *as the lifted prototype states it* (no repair), so a lost argument or
  return value shows up as a wrong result. `lift_support.h` (RetDec) and
  `ghidra_types.h` define only generic intrinsics (software `fs:[0]`,
  `round`, MMX ops from the Intel manual). `ghidra_assemble.py` rebuilds
  Ghidra's output into compilable C; its data-layout heuristic is itself a
  limitation (below).
- `lift_check.py` builds with clang for arm64 and x86-64 and scores each
  kernel; `lift_table.py` prints the table. arm64 and x86-64 gave
  identical verdicts for every cell [C].

```sh
python3 experiments/lift_fixtures/build.py            # fixtures + references
python3 experiments/lift_fixtures/lift_check.py local/lift/ghidra \
    --tool ghidra --json local/lift/out/ghidra_check.json
python3 experiments/lift_fixtures/lift_table.py local/lift/out/retdec_raw.json \
    local/lift/out/retdec_support.json local/lift/out/ghidra_check.json
```

## Results (arm64; x86-64 identical) [C]

Cell = verdict `exact+close/total`; `close` is within 4 ulp.

| Kernel | RetDec | RetDec + support | Ghidra |
|---|---|---|---|
| `f1_table_sum`, `f1_ptr_chain` | crash | crash | no compile |
| `f2_dot3` | no compile | exact | exact |
| `f2_len3f` | no compile | WRONG 0/24 | close 16+8/24 |
| `f2_poly`, `f2_trig` | no compile | WRONG | WRONG |
| `f2_round_trunc` | no compile | WRONG 25/27 | WRONG 15/27 |
| `f3_cdecl`, `f3_stdcall` | exact | exact | exact |
| `f3_fastcall` | WRONG | WRONG | exact |
| `f3_ret64` | WRONG | WRONG | exact |
| `f3_retfloat` | exact | exact | WRONG |
| `f4_run` | crash | crash | no compile |
| `f5_guarded` | no compile | WRONG 7/9 | exact 9/9 |
| `f6_adds` | no compile | no compile | exact |
| `f6_madd`, `f6_pack` | no compile | no compile | WRONG |

Exact kernels out of 17: RetDec 3 raw, 4 with support; Ghidra 7 (+1
close); union of both 8. "WRONG" cells compile and run without error, so
silent miscompilation is the main risk: 7 such cells for RetDec+support,
6 for Ghidra.

## Cause of each failure and its class

Class: **inherent** (a property of the platform or hardware),
**tool** (this tool, this version) or **generic** (a generic mechanism,
independent of the tool, would remove it).

| # | Observation | Cause | Class |
|---|---|---|---|
| 1 | `f1`, `f4` RetDec crash (SIGSEGV) | The lifted C turns a global into a host variable and indexes it with 32-bit arithmetic: `*(int32_t *)((4 * v3 & 48) + (int32_t)&g2)` [C, `fix1.c`]. The 64-bit address of `g2` is truncated to 32 bits before the dereference | inherent for any 32-bit-address model above 4 GiB; fixable only if data lives below 4 GiB (x86-64 non-PIE with a small `__PAGEZERO`, not arm64: see `LOWMAP` in `docs/NATIVE_FEASIBILITY.md`) or every access adds a guest-memory base |
| 2 | `f1` Ghidra no compile (`int[16] + uint`) | Globals typed as arrays, then address arithmetic on the symbol in 32-bit integers | tool (typing) plus generic: data symbolization |
| 3 | `f4` Ghidra no compile (`PTR_PTR_0040303c` undeclared, `code` is `void`) | vtable data not materialized; function pointer type is lost | generic: emit `.data`/`.rdata` as arrays, type indirect calls |
| 4 | `f3_fastcall` RetDec wrong | Prototype has only the two stack args; register args lost | tool (Ghidra recovers all four) |
| 5 | `f3_ret64` RetDec wrong | `EDX` half of the return dropped | tool |
| 6 | `f2_len3f` RetDec wrong | Lifted body is empty: `int32_t result; return result;` (the `fsqrt` and the float store were dropped) [C, `local/lift/retdec/fix2.c`] | tool |
| 7 | `f2_trig`, `f2_poly`, `f2_round_trunc`, `f3_retfloat` wrong (Ghidra) | Ghidra's code is structurally right (e.g. `f3_retfloat` returns `float10` and reads `_DAT_00403038`), but the constant is read from memory and my assembler's layout heuristic typed it `double` where the code loads `float` | my heuristic, not Ghidra: needs access-width-based typing from p-code (`// GLOBAL ... access-size` lines are now exported); not achieved |
| 8 | `f2_round_trunc` RetDec 25/27 | `llvm.round` is half-away-from-zero, `frndint` is nearest-even | tool; generic fix: map to `rint()` |
| 9 | `f2_*` RetDec no compile raw | `llvm_round_f64` undeclared | tool (support header supplies it) |
| 10 | `f5` RetDec raw no compile, 7/9 with support | `__readfsdword`/`__writefsdword` left as intrinsics (supplied by the software TEB); the 2 remaining mismatches were not diagnosed | generic (software TEB) for the frame chain; the rest [U] |
| 11 | `f5` Ghidra exact | `ExceptionList` global plus permissive typing; **frame register/restore only, nothing raises** | not a test of exception dispatch [U] |
| 12 | `f6` MMX: no compile (RetDec: `__asm_pxor`), Ghidra: `pmaddwd` etc. undefined | Intrinsics left unresolved; with ops defined, `f6_adds` is exact | tool; generic fix: map MMX ops (SIMDe or hand-written, 3 done here) |
| 13 | `f6_madd`, `f6_pack` Ghidra wrong | MM-register state across statements is not tracked, so results are dropped and the function returns `void` | tool |
| 14 | x87 precision | 80-bit vs 64-bit/32-bit results differ by up to 2 ulp even in correct code | inherent on arm64 (no 80-bit hardware) and on x86-64 SSE |

## Reading the result

- No tool is a drop-in: even the better one (Ghidra with generic support)
  gets 8 of 17 right on the easy synthetic cases, and each tool fails on
  something the other handles. Combining tools is possible but needs a
  verification oracle per function (a differential test, as here).
- The platform-inherent issue is memory (items 1, 2, 3): lifted code is
  only correct if guest addresses are mapped identically, or every access
  is translated. Identity mapping works for an x86-64 non-PIE process and
  not for an arm64 process (`docs/NATIVE_FEASIBILITY.md` §2). Address
  translation is a generic mechanism (a base-plus-offset on each load and
  store) that neither lifter provides; it was **not** implemented here.
- Hand-written generic support already moved results (software TEB,
  `rint`, three MMX operations), but each is a patch for one pattern. The
  data-typing problem (items 2, 3, 7) is the one that decides feasibility:
  it needs a reliable recovery of data layout and access widths for every
  global in a relocation-stripped image, and nothing here shows that.
- Not tested: exception *dispatch* (a fault that is raised and handled),
  `GetProcAddress`/import calling, real VC6 output, any lifter beyond the
  two, whole-binary runs (the fixtures are 17 tiny functions).
