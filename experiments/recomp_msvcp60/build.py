#!/usr/bin/env python3
"""Builds the opt-in msvcp60 fixtures into local/msvcp60/ (gitignored).

  p60.exe       our test program (main.c)
  p60mod.dll    our second module (mod.c)
  msvcp60.dll   Wine's msvcp60 from the reference runtime (Sikarugir CX
                24.0.7, installed by `cmr_launch.py setup-runtime`; LGPL-2.1+)

The DLL is third-party: it and the code lifted from it stay under local/ and
are never committed or bundled. Usage: build.py
"""
import hashlib
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "../recomp_fixtures"))
import build as fx  # noqa: E402  (shared toolchain helpers)

OUT = os.path.join(fx.ROOT, "local/msvcp60")
SOURCE = os.path.join(
    fx.ROOT, "local/tools/cx-runtime/wswine.bundle/lib/wine/i386-windows/"
    "msvcp60.dll")
SHA256 = "03c81f12f7308d615b2b14b48d48e0eab09f5541ba12eb39e078fa2c338d3de6"


def main():
  if not os.path.exists(SOURCE):
    sys.exit("msvcp60.dll missing: run "
             "`python3 tools/launch/cmr_launch.py setup-runtime`")
  data = open(SOURCE, "rb").read()
  if hashlib.sha256(data).hexdigest() != SHA256:
    sys.exit(f"{SOURCE} is not the pinned msvcp60.dll")
  os.makedirs(OUT, exist_ok=True)
  shutil.copyfile(SOURCE, os.path.join(OUT, "msvcp60.dll"))
  libs = ["-nostdlib", "-lkernel32"]
  fx.run(fx.ZIG + fx.X86 + [os.path.join(HERE, "mod.c"), "-o",
                            f"{OUT}/p60mod.dll", "-shared", "-Wl,--entry="
                            "mod_entry@12", "-Wl,--image-base=0x11000000",
                            "-Wl,--no-dynamicbase"] + libs)
  fx.strip_relocs(f"{OUT}/p60mod.dll")
  eh = fx.msvcrt_eh_lib(OUT)
  fx.run(fx.ZIG + fx.X86 + [os.path.join(HERE, "main.c"),
                            os.path.join(fx.HERE, "rt.c"), eh, "-o",
                            f"{OUT}/p60.exe", "-Wl,--entry=p60_start",
                            "-Wl,--subsystem,console", "-Wl,--no-dynamicbase",
                            "-Wl,--image-base=0x400000"] + libs)
  fx.strip_relocs(f"{OUT}/p60.exe")


if __name__ == "__main__":
  sys.exit(main())
