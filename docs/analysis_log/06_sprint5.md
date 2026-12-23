# Sprint 5: failed approaches and findings

## Failed approaches

- **Clean checkout.** The smoke suite passed 16 of 18 in a fresh clone: its
  Wine references lived under gitignored `local/`. They are now in
  `tests/references/`.
- **Lifting all modules at their preferred bases.** `dx5drv.dll` overlaps
  `dx7drv.dll`; the lifter refuses. `dx5drv` is mapped at `68000000`.
- **First compile of the lifted game.** Duplicate labels: a `DIV`/`IDIV`
  inside an x87 run was emitted twice (patch 0035, fixture
  `x87_idiv_mixed`).
- **First native run.** `_acmdln` was null: data exports were initialised
  before the command line existed (patch 0036, fixture
  `crt_acmdln_static`).
- **A build failure hidden by the smoke suite.** A removed helper broke
  `cmr_native.py build`, and `smoke.py` then tested the old binary. Check
  the build's exit status before reading smoke results.
- **Watchdog.** Window activation stamped a "first frame" before any present,
  so startup stalls looked like a running program (patch 0037).

## msvcp60

The first run of the new suite matched 28 of 30 records. The stream test
needed five msvcrt names one after another (patch 0040): `setlocale`,
`___lc_codepage_func`, `___lc_handle_func`, `_vsnprintf`,
`__uncaught_exception`.

## atl.dll

Lifting Wine's `atl.dll` (rebased to `69000000`, its preferred base is
`msvcp60`'s; function list from a Ghidra export) gets past `AtlAxWinInit`.
Stops met inside it, in order: `ntdll!_vsnprintf`, `ucrtbase!strlen`, then a
fault on guest address `0x400` in `__stdio_common_vsprintf`, whose handlers
read the 64-bit `options` argument as one 32-bit slot.

Seen on the way: about one fatal report in thirty faulted while walking the
host stack and reported that fault instead. The stack walk read past the top
of the main guest stack.

## Window start-up and the ActiveX boundary

- `atl.dll`'s classes are Unicode and the game superclasses one with an ANSI
  class, so class lookup alone was not enough: messages need converting
  (patch 0044).
- `CreateWindowExA` by class atom failed. The game ignores the failure and
  waits in `GetMessageA`, so it showed as a hang (patch 0045).
- The window procedure is ATL's `_WndProcThunk`, two instructions written
  into the object at `0040395c`. A static lifter has no code for it; only
  that exact form is now run (patch 0046).
- Native runs stopped here, in the control's construction, as agreed: the
  ActiveX control is a major obstacle, not another small gap.
