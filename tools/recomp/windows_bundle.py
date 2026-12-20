#!/usr/bin/env python3
"""Packs the validation fixtures into a bundle to run on real Windows.

Copies the original synthetic fixture images (built from this repository's
sources; never game files) of every regress.py suite into
local/windows_bundle/<suite>/, with validate_windows.py and a manifest of
suites, arguments and SHA-256 sums, and zips it. Build the images first
(`regress.py --rebuild`).

Usage: windows_bundle.py [--out DIR]
"""
import argparse
import hashlib
import json
import os
import shutil
import sys
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
sys.path.insert(0, HERE)
import regress  # noqa: E402

FIXALL = ("local/lift", "fix_all.exe", [])


def suite_files(name):
  """Returns (source dir, exe name, extra files, guest args) for a suite."""
  if name == "fixall":
    d, exe, _ = FIXALL
    return d, exe, [], regress.SUITES[name][1]
  _, _, outdir, exe, dlls, _, _ = regress.REBUILD[name]
  return outdir, exe + ".exe", dlls, regress.SUITES[name][1]


def sha256(path):
  """Returns the hex SHA-256 of a file."""
  with open(path, "rb") as f:
    return hashlib.sha256(f.read()).hexdigest()


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  ap.add_argument("--out", default=os.path.join(ROOT, "local/windows_bundle"))
  a = ap.parse_args()
  shutil.rmtree(a.out, ignore_errors=True)
  os.makedirs(a.out)
  manifest = {"created": time.strftime("%Y-%m-%dT%H:%M:%S%z"), "suites": {}}
  for name in regress.SUITES:
    src, exe, dlls, args = suite_files(name)
    dst = os.path.join(a.out, name)
    os.makedirs(dst)
    sums = {}
    for f in [exe] + dlls:
      path = os.path.join(ROOT, src, f)
      if not os.path.exists(path):
        sys.exit(f"missing {path}: run regress.py --rebuild first")
      shutil.copy(path, dst)
      sums[f] = sha256(path)
    manifest["suites"][name] = {"dir": name, "exe": exe, "args": args,
                                "sha256": sums}
  shutil.copy(os.path.join(HERE, "windows/validate_windows.py"), a.out)
  with open(os.path.join(a.out, "manifest.json"), "w") as f:
    json.dump(manifest, f, indent=1)
  zpath = a.out.rstrip("/") + ".zip"
  with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
    for dp, _, fs in os.walk(a.out):
      for fn in fs:
        full = os.path.join(dp, fn)
        z.write(full, os.path.relpath(full, a.out))
  print("bundle:", a.out)
  print("zip:   ", zpath)
  print("On Windows x86-64: unzip, then `py -3 validate_windows.py`.")


if __name__ == "__main__":
  main()
