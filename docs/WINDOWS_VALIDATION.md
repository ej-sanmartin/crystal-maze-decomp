# Windows validation workflow (x86recomp fixtures)

**Status: not run.** No result in this repository comes from real Windows
hardware. The references are Wine under Rosetta 2 (macOS); the known
divergences blamed on Rosetta (x87 last bits, MMX aliasing, FNSTENV tag
word) are therefore unadjudicated [U] until the steps below are run on a
genuine Windows x86-64 machine.

## What runs

Every `regress.py` suite, as original synthetic images built from this
repository (no game files): `fixall` (the 17 fixture kernels), `regfix`
(x87, MMX, SEH, `#DE`, cross-module and COM-style dispatch), `synth` (the
multi-module app incl. ddraw/d3d7 rendering and dsound), `synth_stage0`
and `synth_offscreen` (rendering repros).

## Steps

macOS (builds the images and the bundle):

```sh
python3 tools/recomp/regress.py --rebuild        # images, lift, host apps
python3 tools/recomp/windows_bundle.py           # local/windows_bundle.zip
```

Windows x86-64 (Python 3.8+ only; the one command):

```sh
py -3 validate_windows.py
```

It runs every suite, writes `results/<suite>.txt` and
`results/windows_results.json` and zips them to `windows_results.zip`.
Bundle files are checked against SHA-256 sums first; a tampered or
incomplete bundle is reported `bundle-corrupt`, not run.

Back on macOS:

```sh
python3 tools/recomp/windows_compare.py windows_results.zip
```

This diffs the Windows run (as reference) against the Wine/Rosetta
reference and the native build, with **no annotations applied**, and writes
`local/windows/compare.{json,md}`. `compat_report.py` shows the status.

## Trust rules

- `host.valid_reference` is true only for genuine Windows (not Wine, not a
  `--runner`) on AMD64/x86-64. On Windows-on-ARM (emulated) or anything else
  the comparison carries a "NOT a Windows x86-64 validation" banner.
- Expect GPU- or driver-dependent differences in `synth*` rendering
  records (D3D7 runs through the OS compatibility layer). Treat them as
  findings to classify, not failures to hide.
- After a genuine run: classify each divergence (reference quality,
  runtime bug, driver difference), update `known_divergences.json`, and
  only then record "validated on Windows" in `RECOMP_EVALUATION.md`.
