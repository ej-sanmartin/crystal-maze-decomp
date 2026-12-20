#!/usr/bin/env python3
"""Runs the recomp validation fixtures on real Windows and exports results.

Single command (Windows x86-64, Python 3.8+, standard library only), from
the bundle directory made by tools/recomp/windows_bundle.py:

    py -3 validate_windows.py

It runs every suite in manifest.json (the fixture kernels, the regression
suites and the synthetic multi-module app; x87/MMX/exception/rendering
records are part of those), stores each suite's records in
results/<suite>.txt and writes results/windows_results.json plus
windows_results.zip. Copy the zip back and run
`tools/recomp/windows_compare.py <zip>` on the macOS side.

The bundle holds only original synthetic fixtures (no game files). The
results are tagged `valid_reference` only when the host is genuine Windows
on x86-64 (not Wine, not Windows-on-ARM emulation).

Usage: validate_windows.py [--bundle DIR] [--out DIR] [--timeout S]
                           [--runner PROG ...] [suite ...]
  --runner  launch each exe through PROG (pipeline tests only; the result
            is then never a valid reference).
"""
import argparse
import ctypes
import hashlib
import json
import os
import platform
import re
import subprocess
import sys
import time
import zipfile

RECORD = re.compile(r"^\S+ i [0-9a-fA-F]+ => ")


def is_wine():
  """True if running under Wine (ntdll exports wine_get_version)."""
  if os.name != "nt":
    return False
  try:
    return hasattr(ctypes.WinDLL("ntdll"), "wine_get_version")
  except OSError:
    return False


def host_info(runner):
  """Describes the host; `valid_reference` is the only trust flag."""
  arch = os.environ.get("PROCESSOR_ARCHITEW6432") or os.environ.get(
      "PROCESSOR_ARCHITECTURE", platform.machine())
  info = {
      "system": platform.system(), "release": platform.release(),
      "version": platform.version(), "machine": platform.machine(),
      "architecture": arch,
      "cpu": os.environ.get("PROCESSOR_IDENTIFIER", platform.processor()),
      "python": platform.python_version(), "wine": is_wine(),
      "runner": runner or None,
  }
  info["valid_reference"] = (info["system"] == "Windows" and not info["wine"]
                             and arch.upper() in ("AMD64", "X86_64")
                             and not runner)
  return info


def sha256(path):
  """Returns the hex SHA-256 of a file."""
  h = hashlib.sha256()
  with open(path, "rb") as f:
    for chunk in iter(lambda: f.read(1 << 20), b""):
      h.update(chunk)
  return h.hexdigest()


def run_suite(bundle, name, spec, out, timeout, runner):
  """Runs one suite; returns its result dict and writes <name>.txt/.err."""
  sdir = os.path.join(bundle, spec["dir"])
  exe = os.path.join(sdir, spec["exe"])
  res = {"exe": spec["exe"], "args": spec["args"]}
  want = spec.get("sha256", {})
  bad = [f for f, h in want.items()
         if not os.path.exists(os.path.join(sdir, f))
         or sha256(os.path.join(sdir, f)) != h]
  if bad:
    res.update(status="bundle-corrupt", detail=bad)
    return res
  t0 = time.time()
  try:
    r = subprocess.run(runner + [exe] + spec["args"], cwd=sdir,
                       capture_output=True, timeout=timeout)
    code, so, se = r.returncode, r.stdout, r.stderr
    status = "ok" if code == 0 else "nonzero-exit"
  except subprocess.TimeoutExpired as e:
    code, so, se, status = None, e.stdout or b"", e.stderr or b"", "timeout"
  except OSError as e:
    code, so, se, status = None, b"", str(e).encode(), "launch-failed"
  text = so.decode("utf-8", "replace").replace("\r\n", "\n")
  with open(os.path.join(out, name + ".txt"), "w", newline="\n") as f:
    f.write(text)
  with open(os.path.join(out, name + ".err"), "wb") as f:
    f.write(se)
  res.update(status=status, exit_code=code, seconds=round(time.time() - t0, 1),
             records=sum(1 for l in text.split("\n") if RECORD.match(l)),
             output_sha256=hashlib.sha256(text.encode()).hexdigest())
  return res


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  here = os.path.dirname(os.path.abspath(__file__))
  ap.add_argument("--bundle", default=here)
  ap.add_argument("--out", default=os.path.join(here, "results"))
  ap.add_argument("--timeout", type=int, default=600)
  ap.add_argument("--runner", nargs="+", default=[])
  ap.add_argument("suites", nargs="*")
  a = ap.parse_args()
  with open(os.path.join(a.bundle, "manifest.json")) as f:
    manifest = json.load(f)
  os.makedirs(a.out, exist_ok=True)
  host = host_info(a.runner)
  if not host["valid_reference"]:
    print("WARNING: not genuine Windows x86-64; results are NOT a valid "
          "Windows reference:", host, file=sys.stderr)
  results = {}
  for name, spec in manifest["suites"].items():
    if a.suites and name not in a.suites:
      continue
    print(f"[{name}] running {spec['exe']} {' '.join(spec['args'])}",
          flush=True)
    results[name] = run_suite(a.bundle, name, spec, a.out, a.timeout,
                              a.runner)
    print(f"[{name}] {results[name]['status']}, "
          f"{results[name].get('records', 0)} records", flush=True)
  doc = {"bundle": manifest.get("created"), "host": host,
         "suites": results,
         "finished": time.strftime("%Y-%m-%dT%H:%M:%S%z")}
  with open(os.path.join(a.out, "windows_results.json"), "w") as f:
    json.dump(doc, f, indent=1)
  zpath = os.path.join(os.path.dirname(os.path.abspath(a.out)),
                       "windows_results.zip")
  with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
    for fn in sorted(os.listdir(a.out)):
      z.write(os.path.join(a.out, fn), fn)
  print("wrote", zpath)
  return 0 if all(r["status"] == "ok" for r in results.values()) else 1


if __name__ == "__main__":
  sys.exit(main())
