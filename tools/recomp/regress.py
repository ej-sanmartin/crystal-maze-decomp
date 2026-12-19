#!/usr/bin/env python3
"""Runs the native-recompilation regression suites end to end.

Each suite is a lifted app diffed against its Wine/x86 reference record
(local/**/wine*.txt). Suites flagged `expect_fail` are minimal repros of
known, classified failures (docs/RECOMP_EVALUATION.md): they must still
diverge, so a fix shows up as a change here.

Usage: regress.py [--refresh] [suite ...]
  --refresh   regenerate the references under Wine first (slow; needs
              the Wine runtime and full permissions).
Exit 0 if every suite behaves as expected.
"""
import argparse
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
DRIVER = os.path.join(HERE, "cmr_recomp.py")
APPS = os.path.join(ROOT, "local/recomp/apps.json")

# name: (reference file, guest args, expect_fail)
SUITES = {
    "fixall": ("local/lift/out/wine_x86.txt", [], False),
    "regfix": ("local/regfix/wine.txt", [], False),
    "synth": ("local/synth/wine_all.txt", [], False),
    "synth_stage0": ("local/synth_stage0/wine_gfx.txt", ["gfx"], True),
    "synth_offscreen": ("local/synth_offscreen/wine_gfx.txt", ["gfx"], True),
}


def drive(*args):
  """Runs cmr_recomp.py with `args`; returns the CompletedProcess."""
  return subprocess.run([sys.executable, DRIVER, *args], cwd=ROOT,
                        capture_output=True, text=True)


def run_suite(name, refresh):
  """Runs one suite. Returns (ok, one-line summary)."""
  ref, gargs, expect_fail = SUITES[name]
  exe = json.load(open(APPS))[name]["exe"]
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


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  ap.add_argument("--refresh", action="store_true")
  ap.add_argument("suites", nargs="*", default=list(SUITES))
  args = ap.parse_args()
  bad = 0
  for name in args.suites:
    ok, line = run_suite(name, args.refresh)
    print(f"{'PASS' if ok else 'FAIL'} {name}: {line}")
    bad += not ok
  return 1 if bad else 0


if __name__ == "__main__":
  sys.exit(main())
