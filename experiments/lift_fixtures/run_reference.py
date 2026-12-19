#!/usr/bin/env python3
"""Runs the fixture ground truth and host references; writes outputs.

Ground truth = fix_all.exe (x86 PE) under the existing Wine environment
(tools/launch/macos.py, imported read-only). References = host builds.
Outputs go to local/lift/out/<name>.txt. Usage: run_reference.py
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
sys.path.insert(0, os.path.join(ROOT, "tools/launch"))
import macos  # noqa: E402

LIFT = os.path.join(ROOT, "local/lift")
OUT = os.path.join(LIFT, "out")


def main():
  os.makedirs(OUT, exist_ok=True)
  local = os.path.join(ROOT, "local")
  p = macos.paths(local)
  env = macos.wine_env(local, debug="-all")
  r = subprocess.run([macos.wine_bin(p["runtime"]), os.path.join(LIFT, "fix_all.exe")],
                     env=env, capture_output=True, timeout=300)
  open(os.path.join(OUT, "wine_x86.txt"), "wb").write(r.stdout)
  print("wine exit", r.returncode, "lines", r.stdout.count(b"\n"),
        r.stderr[-200:].decode(errors="replace"))
  subprocess.run([macos.wine_bin(p["runtime"], "wineserver"), "-k"], env=env,
                 check=False)
  for name in ("host_arm64", "host_x86_64"):
    r = subprocess.run([os.path.join(LIFT, name)], capture_output=True)
    open(os.path.join(OUT, name + ".txt"), "wb").write(r.stdout)
    print(name, "exit", r.returncode, "lines", r.stdout.count(b"\n"))


if __name__ == "__main__":
  sys.exit(main())
