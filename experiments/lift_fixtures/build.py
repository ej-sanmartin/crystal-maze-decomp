#!/usr/bin/env python3
"""Builds the lifting fixtures into local/lift/ (gitignored).

Outputs
  fix<N>.dll     x86 PE, no imports, no CRT, no relocs (lifter input), N=1..6
  fix_all.exe    x86 PE ground-truth runner (run under Wine)
  host_arm64     portable reference, macOS arm64
  host_x86_64    portable reference, x86-64 (Rosetta here; Windows via zig)
  host_win64.exe portable reference for Windows x86-64 (built, not run here)

Needs `python -m ziglang` (local/venv) and Apple clang. Usage: build.py
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
OUT = os.path.join(ROOT, "local/lift")
ZIG = [os.path.join(ROOT, "local/venv/bin/python"), "-m", "ziglang", "cc"]
X86 = ["-target", "x86-windows-gnu", "-mcpu=pentium_mmx", "-mmmx", "-O1", "-fno-builtin",
       "-fno-stack-protector", "-fno-asynchronous-unwind-tables"]
FIXED = ["-Wl,--no-dynamicbase", "-Wl,--image-base=0x10000000"]
NOCRT = ["-nostdlib", "-Wl,--entry=fix_dll_entry@12"]


def run(cmd):
  print("+", " ".join(cmd))
  env = dict(os.environ,
             ZIG_GLOBAL_CACHE_DIR=os.path.join(ROOT, "local/zigcache"),
             ZIG_LOCAL_CACHE_DIR=os.path.join(ROOT, "local/zigcache"))
  subprocess.run(cmd, check=True, cwd=HERE, env=env)


def strip_relocs(path):
  """Marks a PE as RELOCS_STRIPPED and empties its base-reloc directory.

  Reproduces the property measured on Maze.exe (characteristics 0x10f, no
  reloc directory). Only applied to our own fixture builds.
  """
  data = bytearray(open(path, "rb").read())
  pe = int.from_bytes(data[0x3c:0x40], "little")
  chars = int.from_bytes(data[pe + 22:pe + 24], "little") | 0x0001
  data[pe + 22:pe + 24] = chars.to_bytes(2, "little")
  opt = pe + 24
  nrva = int.from_bytes(data[opt + 92:opt + 96], "little")
  if nrva > 5:  # data directory 5 = base relocations
    data[opt + 96 + 5 * 8:opt + 96 + 6 * 8] = bytes(8)
  open(path, "wb").write(data)


def main():
  os.makedirs(OUT, exist_ok=True)
  for n in range(1, 7):
    run(ZIG + X86 + [f"-DFIX_ONLY={n}", "-shared", "fixtures.c", "dll_entry.c", "-o",
                     f"{OUT}/fix{n}.dll"] + FIXED + NOCRT)
    strip_relocs(f"{OUT}/fix{n}.dll")
  run(ZIG + X86 + ["fixtures.c", "harness.c", "-o", f"{OUT}/fix_all.exe",
                   "-nostdlib", "-lkernel32", "-Wl,--entry=fix_start",
                   "-Wl,--subsystem,console"])
  host = ["-O1", "-ffp-contract=off", "-fno-builtin", "-DFIX_HOST", "fixtures.c", "harness.c"]
  run(["clang", "-arch", "arm64"] + host + ["-o", f"{OUT}/host_arm64"])
  run(["clang", "-arch", "x86_64"] + host + ["-o", f"{OUT}/host_x86_64"])
  run(ZIG + ["-target", "x86_64-windows-gnu", "-O1", "-fno-builtin",
             "-DFIX_HOST", "fixtures.c", "harness.c", "-o",
             f"{OUT}/host_win64.exe"])


if __name__ == "__main__":
  sys.exit(main())
