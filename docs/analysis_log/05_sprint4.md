# Analysis log: sprint 4 (legacy Windows runtime interoperability)

Part of the chronological log (index: `docs/ANALYSIS_LOG.md`).
Tags: **[C]** confirmed, **[P]** probable, **[U]** unknown.

## Phase 0

- Split this log by period (it was 307 lines); moved the hand-written
  assembly of the C++ EH fixture group out of `grp_cxx.c` into
  `grp_cxx_asm.h` and the matrix helpers of the demo into `synth_math.h`.

## Failed or abandoned approaches (phases 5-6)

- **Reusing Wine's `msvcrt.dll` as a lifted module.** Rejected [C]: 341k
  instructions with unsupported `movddup` (7 sites), `pshufb` (6),
  `fisttp` (2); critical sections with a NULL `DebugInfo` (fixed
  separately, patch 0027); `__wine_dbg_*` imports with a calling convention
  the HLE does not model; `--base` collided with the exe image. msvcrt is
  an HLE instead.
- **Host libm for `tan`, `asin`, `acos`, `atan`.** 1-ulp mismatches against
  Wine. Replaced by x87-model sequences; two cases remained and one was
  fixed by forcing 64-bit precision in `asin`/`acos`. `tan(e)` stays a
  declared divergence (`known_divergences.json`, FPTAN) [C]. `sin`, `cos`,
  `exp`, `log`, `log10`, `pow` use the host libm and may differ in the last
  bit from the CRT on other inputs [U].
- **NaN sign.** Host NaN had the wrong sign on domain errors; Wine returns
  the negative x87 default NaN. Fixed in `RetST0`.
- **`sprintf` ties.** `%.0f` of 2.5 gave 2, msvcrt gives 3 (round half away
  from zero on exact decimal ties); fixed with `IsDecimalTie`.
- **`sync_cs_deleted` record.** What `DeleteCriticalSection` leaves in the
  struct is unspecified and unreliable against Wine; not recorded.
- **`HLE_ALIAS` ordering.** First version resolved the target before it was
  registered; aliases now resolve after the registry scan.
- **`MATH1` macro.** Hid names from `hle_registry.py`; replaced by templates
  with explicit `HLE` lines.
- **Library split.** Putting the shared stdio engines in `recomp_ucrt` made
  the runtime library depend on it; the engines live in the runtime library
  and only errno-dependent file functions are in `recomp_ucrt`.
- **Probe calling-convention bug (my fixture).** A new fixture called
  `InitializeCriticalSectionEx`/`EnterCriticalSection` through `cdecl`
  function pointers; stdcall callees popped the arguments and the caller
  did again. Wine crashed at `EIP=ffffffff` (winedbg dump) and the native
  ini/registry records read garbage. Fixed with `WINAPI_` pointer types;
  always declare dynamically resolved Win32 pointers `stdcall`.
- **Native test hang.** `cmr_native.py test` stalled on a macOS "reopen
  windows" modal after the app was killed. Not a code bug; fixed with
  `defaults write dev.cmr.native ApplePersistenceIgnoreState YES`.
- **msvcp60 probe, first runs.** The DLL must sit next to the exe under its
  real name; then DllMain failed on `InitializeCriticalSectionEx`, then
  `__iob_func`, then `IsBadStringPtrA` (patch 0034). A later probe version
  also crashed under Wine because a mangled name (`operator+`) was wrong
  and its pointer was NULL; the native run died at the same call.

## Results

- msvcrt names without handler: 119 before, 15 now (census). regfix 3727 to
  4314 records, 0 silent-wrong. Wine msvcp60 lifted: 20/20 exact
  (`docs/MSVCP60.md`).
