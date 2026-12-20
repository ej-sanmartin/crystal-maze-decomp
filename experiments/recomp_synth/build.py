#!/usr/bin/env python3
"""Builds the synthetic multi-module app into local/synth/ (gitignored).

  synth.exe        x86 PE32 console exe (base 0x400000, relocs stripped)
  synth_geo.dll    x86 PE32 DLL, base 0x10000000
  synth_io.dll     x86 PE32 DLL, base 0x10100000
  synth.manifest   lifter manifest (`resume` site of the SEH cases)

Variants (minimal repros): SYNTH_OUT=<dir> and SYNTH_CFLAGS="-DX" build into
another directory, e.g. -DSYNTH_STAGE0_DEFAULT or -DSYNTH_RT_OFFSCREEN.

Reuses the helpers of experiments/recomp_fixtures/build.py. Needs
`python -m ziglang` in local/venv. Usage: build.py
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "../recomp_fixtures"))
import build as fx  # noqa: E402

OUT = os.path.join(fx.ROOT, os.environ.get("SYNTH_OUT", "local/synth"))
CFLAGS = os.environ.get("SYNTH_CFLAGS", "").split()
FIX = os.path.join(HERE, "../recomp_fixtures")


def run(cmd):
  fx.OUT = OUT
  print("+", " ".join(cmd))
  env = dict(os.environ,
             ZIG_GLOBAL_CACHE_DIR=os.path.join(fx.ROOT, "local/zigcache"),
             ZIG_LOCAL_CACHE_DIR=os.path.join(fx.ROOT, "local/zigcache"))
  subprocess.run(cmd, check=True, cwd=HERE, env=env)


def main():
  os.makedirs(OUT, exist_ok=True)
  rt = os.path.join(FIX, "rt.c")
  dll = ["-shared", "-nostdlib", "-lkernel32", "-Wl,--entry=mod_entry@12",
         "-Wl,--no-dynamicbase"]
  for src, name, base in (("synth_geo.c", "synth_geo", "0x10000000"),
                          ("synth_io.c", "synth_io", "0x10100000")):
    run(fx.ZIG + fx.X86 + ["-I" + FIX, src, rt, "-o", f"{OUT}/{name}.dll",
                           f"-Wl,--image-base={base}"] + dll)
    fx.strip_relocs(f"{OUT}/{name}.dll")
  exe = f"{OUT}/synth.exe"
  # -nostdlib drops zig's bundled mingw headers; windows.h comes back with
  # -isystem (only the gfx/audio translation units use it).
  zig_lib = subprocess.check_output(
      fx.ZIG[:3] + ["env"], text=True).split('.lib_dir = "')[1].split('"')[0]
  zig_lib = os.path.join(fx.ROOT, zig_lib)  # absolute paths pass through
  win = ["-isystem", os.path.join(zig_lib, "libc/include/any-windows-any")]
  eh_lib = fx.msvcrt_eh_lib(OUT)
  run(fx.ZIG + fx.X86 + win + CFLAGS + ["-I" + FIX, "-DCXX_NO_XMOD", "synth_core.c",
                         "synth_gfx.c", "synth_clipper.c", "synth_audio.c", "synth_demo.c",
                         "synth_diag.c", os.path.join(FIX, "grp_cxx.c"), rt, eh_lib,
                         "-o", exe, "-nostdlib",
                         "-lkernel32", "-luser32", "-lddraw", "-lntdll",
                         "-Wl,--entry=synth_start", "-Wl,--subsystem,console",
                         "-Wl,--no-dynamicbase", "-Wl,--image-base=0x400000"])
  fx.strip_relocs(exe)
  base, rva = fx.export_rva(exe, "resume_to")
  open(f"{OUT}/synth.manifest", "w").write(f"resume {base + rva:08X}\n")
  print("resume site", hex(base + rva))


if __name__ == "__main__":
  sys.exit(main())
