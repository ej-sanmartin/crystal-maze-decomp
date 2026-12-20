# Analysis log: native-execution feasibility and interoperability experiments (18 Dec 2026)

Part of the chronological log (index: `docs/ANALYSIS_LOG.md`).
Tags: **[C]** confirmed, **[P]** probable, **[U]** unknown.


## Native-execution feasibility (18 Dec 2026)

Read-only. The Ghidra project and `local/analysis/ghidra_export/` were
not modified, re-imported, or deleted. The launcher was not modified.
No lifter was executed. No `WLD3` payload was decoded. Write-up:
`docs/NATIVE_FEASIBILITY.md`.

Measurements (export TSVs, PE data directories, `objdump --arch-name=x86`):

- `Maze_unpacked.exe` characteristics `0x10f` (`RELOCS_STRIPPED`);
  reloc directory size 0. Engine DLLs have reloc directories and
  distinct preferred bases.
- Game-range functions (`00404080`–`0042c820`): 1,386 x87 ops, 649
  `%fs` accesses, 1,208 `call [reg+disp]`, 42 `call reg`, 562
  `call [abs]`. Audio-range functions: 577 MMX uses (`pmaddwd`,
  `packssdw`, …) and 2,842 x87 ops. `wdengine.dll`: 21,349 x87 ops,
  no MMX, 69 SSE ops in `662701d6`–`662706aa`.
- Game code reaches the audio library only through nine functions in
  `00430070`–`004303e0`. Decompiled C exists for 30 of 2,356 Maze
  functions. `classes.tsv` is empty.
- `webdriver.dll` imports 186 `wdengine.dll` symbols by name,
  including `geWorld_AddWTPortal`. `wdengine.dll` exports `WTTimer`,
  `WTTicker`, `WTMutex`, `WTProfiler`.

Not done, so not claimed: any translator failing, a Genesis3D header
match, which `dx*drv` and which audio backend the played session used.

## Native interoperability experiments (18 Dec 2026, second pass)

Write-ups: `GENESIS3D_COMPARISON.md`, `COM_INTERFACES.md`,
`LIFTING_EXPERIMENTS.md`, `RUNTIME_OBSERVATIONS.md`, and the updated
`NATIVE_FEASIBILITY.md`. The Ghidra project was only read; the launcher was
not changed. One game run was added (`+file`, 90 s, unmodified `Maze.exe`).

**Correction.** `webdriver.dll` imports **492** `wdengine.dll` names (181 C,
311 C++), read from the PE import table. The "186" above came from the
Ghidra `imports.tsv`, which lists only the plain C names. Always count
imports from the PE tables, not the Ghidra export.

Failed, discarded or confounded approaches (so they are not repeated):

- **Layout-blind diff test.** Comparing public Genesis3D C against the DLL
  with the published struct layout gave 43 of 86 "different". The cause was
  the layout, not logic (see the `padded4` hypothesis). Two earlier false
  positives were also removed: random inputs violating preconditions
  (boxes with Min>Max, non-unit quaternions) and an ulp metric that blows
  up on cancelling sums (replaced by a scaled absolute tolerance).
- **`msvc_names` scope order.** Scope was decoded outermost-first
  (`Foo::Bar` printed as `Bar::Foo`); found by comparing with Ghidra names;
  fixed with a regression test.
- **Binding call sites to interfaces by vtable displacement.** Measured on
  `Maze.exe`: 373 `call [reg+disp]` sites, 161 on a typelib slot offset,
  median 18 candidate interfaces, none unique. Needs data flow, not offsets.
- **Emulator setup.** Unicorn aborts (exit 132) inside the agent sandbox;
  run it with full permissions. `FS_BASE` is not settable in 32-bit mode;
  a GDT with ring-0 selectors is used (RPL 3 selectors faulted).
- **RetDec.** `--stop-after bin2llvmir` writes no output (plain run works).
  It needs libcrypto 1.1: built OpenSSL locally and patched the binary with
  `install_name_tool` plus `codesign` because the Python re-exec strips
  `DYLD_*`. Raw output does not compile without `llvm_round_f64`,
  `__readfsdword`/`__writefsdword` (support header added).
- **Ghidra data typing.** `ghidra_assemble.py` guesses data layout from
  access sizes; it typed `float` constants as `double`, giving wrong
  `f2_trig`, `f2_poly`, `f3_retfloat`. Left as a negative result; a fix needs
  p-code access widths per global. `f5` failed to compile on pointer to
  `undefined4`; fixed with permissive typing flags (decompiler types are
  unreliable), not by editing the lifted code.
- **Harness state.** The reference LCG was shared across modules, so the
  per-module results depended on call order; reseeded per module.
- **`+file` attribution.** The `handle=` field in `NtCreateFile` is the
  address of the output slot, not the handle. Use `CreateFileW returning`.
  The first summarizer also attributed unrelated "not found" lines to the
  previous open and reported `settings`/`wdcaps.ded` as missing; checked
  against the raw log and rewritten.
- **Low-address probe.** `MAP_FIXED` clobbered the probe's own image when
  it was linked low (SIGBUS); now uses hint-only mapping. PIE slide put the
  image at 0x400000 and made it look unmappable. Under Rosetta,
  `-image_base` >= 0x100000 gives "rosetta error: invalid Mach-O magic"
  (cause unknown, not pursued).
- **Wine run.** The harness blocked one Wine launch as "launcher work";
  repeated with approval since it is a trace, not a launcher change.
