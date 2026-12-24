#!/usr/bin/env python3
"""Runs the native-recompilation regression suites end to end.

Each suite is a lifted app diffed against its Wine/x86 reference record
(tests/references/). Suites flagged `expect_fail` are minimal repros of
known, classified failures (docs/RECOMP_EVALUATION.md): they must still
diverge, so a fix shows up as a change here.

Usage: regress.py [--rebuild] [--refresh] [--patches] [suite ...]
  --rebuild   build the fixture images, lift them (regfix with --track-eip)
              and build the host apps first.
  --refresh   regenerate the references under Wine first (slow; needs
              the Wine runtime and full permissions).
  --patches   also check tools/recomp/patches/tests.json: every upstream
              patch needs a test, and its records must pass.
Exit 0 if every suite behaves as expected.
"""
import argparse
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
DRIVER = os.path.join(HERE, "cmr_recomp.py")
APPS = os.path.join(ROOT, "local/recomp/apps.json")

# Wine/x86 records of this repo's own fixtures, committed so a clean checkout
# can run the suites without Wine; --refresh rewrites them (see git diff).
REFS = "tests/references"

# name: (reference file, guest args, expect_fail)
SUITES = {
    "fixall": (f"{REFS}/fixall.txt", [], False),
    "regfix": (f"{REFS}/regfix.txt", [], False),
    "interop": (f"{REFS}/interop.txt",
                ["imp", "com", "dd1", "focus", "acm", "inp", "integ", "sync"], False),
    "synth": (f"{REFS}/synth.txt", [], False),
    "synth_stage0": (f"{REFS}/synth_stage0.txt", ["gfx"], False),
    "synth_offscreen": (f"{REFS}/synth_offscreen.txt", ["gfx"], False),
    # Opt-in: lifts Wine's msvcp60.dll (experiments/recomp_msvcp60).
    "msvcp60": (f"{REFS}/msvcp60.txt", [], False),
}
OPT_IN = ("msvcp60",)  # run only when named


# suite: (build script, build env, image dir, exe, DLLs, libs, lift flags)
REBUILD = {
    "fixall": ("experiments/lift_fixtures/build.py", {}, "local/lift",
               "fix_all", [], "", []),
    "regfix": ("experiments/recomp_fixtures/build.py", {}, "local/regfix",
               "reg_all", ["regdll_a.dll", "regdll_b.dll"], "recomp_ucrt",
               ["--track-eip"]),
    "interop": ("experiments/recomp_interop/build.py", {}, "local/interop",
                "interop", ["idep_a.dll", "idep_b.dll", "fwd.dll",
                            "ifail.dll", "ighost.dll", "isrv.dll"],
                "recomp_d3d7,recomp_dinput8,recomp_dsound,recomp_ucrt",
                ["--track-eip"]),
    "synth": ("experiments/recomp_synth/build.py", {}, "local/synth",
              "synth", ["synth_geo.dll", "synth_io.dll"],
              "recomp_d3d7,recomp_dsound", []),
    "synth_stage0": (
        "experiments/recomp_synth/build.py",
        {"SYNTH_OUT": "local/synth_stage0",
         "SYNTH_CFLAGS": "-DSYNTH_STAGE0_DEFAULT"},
        "local/synth_stage0", "synth", ["synth_geo.dll", "synth_io.dll"],
        "recomp_d3d7,recomp_dsound", []),
    "synth_offscreen": (
        "experiments/recomp_synth/build.py",
        {"SYNTH_OUT": "local/synth_offscreen",
         "SYNTH_CFLAGS": "-DSYNTH_RT_OFFSCREEN"},
        "local/synth_offscreen", "synth", ["synth_geo.dll", "synth_io.dll"],
        "recomp_d3d7,recomp_dsound", []),
    "msvcp60": ("experiments/recomp_msvcp60/build.py", {}, "local/msvcp60",
                "p60", ["p60mod.dll", "msvcp60.dll"], "recomp_ucrt",
                ["--track-eip"]),
}


def drive(*args):
  """Runs cmr_recomp.py with `args`; returns the CompletedProcess."""
  return subprocess.run([sys.executable, DRIVER, *args], cwd=ROOT,
                        capture_output=True, text=True)


def rebuild_suite(name):
  """Builds the fixture images, lifts them and builds the host app.
  Returns (ok, message). Suites without an entry are left alone."""
  if name not in REBUILD:
    return True, "nothing to rebuild"
  script, env, outdir, exe, dlls, libs, flags = REBUILD[name]
  r = subprocess.run([sys.executable, os.path.join(ROOT, script)], cwd=ROOT,
                     env=dict(os.environ, **env), capture_output=True,
                     text=True)
  if r.returncode:
    return False, "image build failed: " + r.stderr[-200:]
  d = os.path.join(ROOT, outdir)
  mods = [a for dll in dlls for a in ("--module", os.path.join(d, dll))]
  r = drive("lift", name, os.path.join(d, exe + ".exe"), *mods,
            "--libs", libs, "--manifest", os.path.join(d, exe + ".manifest"),
            *flags)
  if r.returncode:
    return False, "lift failed: " + r.stderr[-200:]
  r = drive("build", name)
  return r.returncode == 0, "rebuilt" if not r.returncode else r.stderr[-200:]


def run_suite(name, refresh):
  """Runs one suite. Returns (ok, one-line summary)."""
  ref, gargs, expect_fail = SUITES[name]
  exe = json.load(open(APPS))[name]["exe"]
  if refresh and name == "interop":
    # The COM fixture's type library is written by Wine's CreateTypeLib2.
    r = drive("ref", "--out", "local/interop/tlbgen.txt", "--timeout", "120",
              os.path.join(ROOT, "local/interop/tlbgen.exe"))
    if r.returncode or not os.path.exists(
        os.path.join(ROOT, "local/interop/isrv.tlb")):
      return False, "tlbgen under Wine failed: " + r.stderr[-200:]
  if refresh:
    r = drive("ref", "--out", ref, "--timeout", "600", exe, *gargs)
    if r.returncode:
      return False, "reference run failed: " + r.stderr[-200:]
  if not os.path.exists(os.path.join(ROOT, ref)):
    return False, f"missing reference {ref} (use --refresh)"
  r = drive("diff", name, "--reference", ref, "--guest-args", *gargs)
  line = next((l for l in r.stdout.splitlines()
               if l.startswith("records")), r.stdout[-200:])
  failed = r.returncode != 0
  return failed == expect_fail, ("expected failure: " if expect_fail
                                 else "") + line


def _native_smoke_ok(patch, t):
  """Prints and returns whether the last native smoke run passed."""
  path = os.path.join(ROOT, "local/native/smoke_last.json")
  try:
    r = json.load(open(path))
  except (OSError, ValueError):
    r = {"passed": 0, "total": 0}
  ok = r["passed"] == r["total"] and r["total"] >= t["min"]
  print(f"{'PASS' if ok else 'FAIL'} {patch[:48]}: native smoke "
        f"{r['passed']}/{r['total']} checks")
  return ok


def _failcases_ok(patch, t):
  """Prints and returns whether the last failcases run passed the cases
  matching t["kernels"]."""
  path = os.path.join(ROOT, "local/recomp/failcases_last.json")
  try:
    res = json.load(open(path))
  except (OSError, ValueError):
    res = {}
  got = {k: v for k, v in res.items() if re.fullmatch(t["kernels"], k)}
  ok = len(got) >= t["min"] and all(got.values())
  print(f"{'PASS' if ok else 'FAIL'} {patch[:48]}: {sum(got.values())}/"
        f"{len(got)} failcases {t['kernels']}")
  return ok


def check_patches():
  """Checks patches/tests.json against the last diff.json of each suite.
  Returns the number of failed checks (printed)."""
  pdir = os.path.join(HERE, "patches")
  tests = json.load(open(os.path.join(pdir, "tests.json")))["tests"]
  bad = 0
  for p in sorted(f for f in os.listdir(pdir) if f.endswith(".patch")):
    ts = [t for t in tests if t["match"] in p]
    if not ts:
      print(f"FAIL {p}: no regression test declared")
      bad += 1
    for t in ts:
      if t["suite"] == "native":
        bad += not _native_smoke_ok(p, t)
        continue
      if t["suite"] == "failcases":
        bad += not _failcases_ok(p, t)
        continue
      path = os.path.join(ROOT, "local/recomp", t["suite"], "diff.json")
      recs = [r for r in json.load(open(path))["records"]
              if re.fullmatch(t["kernels"], r["name"])]
      wrong = [r for r in recs if r["status"] in ("silent-wrong", "missing")]
      ok = len(recs) >= t["min"] and not wrong
      print(f"{'PASS' if ok else 'FAIL'} {p[:48]}: {len(recs)} "
            f"{t['suite']}/{t['kernels']} records, {len(wrong)} wrong")
      bad += not ok
  return bad


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  ap.add_argument("--refresh", action="store_true")
  ap.add_argument("--rebuild", action="store_true",
                  help="rebuild images, lift and build each suite first")
  ap.add_argument("--patches", action="store_true")
  ap.add_argument("suites", nargs="*",
                  default=[s for s in SUITES if s not in OPT_IN])
  args = ap.parse_args()
  bad = 0
  for name in args.suites:
    if args.rebuild:
      ok, line = rebuild_suite(name)
      print(f"{'PASS' if ok else 'FAIL'} {name}: {line}")
      if not ok:
        bad += 1
        continue
    ok, line = run_suite(name, args.refresh)
    print(f"{'PASS' if ok else 'FAIL'} {name}: {line}")
    bad += not ok
  if "interop" in args.suites:
    import failcases
    bad += failcases.main()
  if args.patches:
    bad += check_patches()
  return 1 if bad else 0


if __name__ == "__main__":
  sys.exit(main())
