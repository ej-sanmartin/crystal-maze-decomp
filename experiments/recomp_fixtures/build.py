#!/usr/bin/env python3
"""Builds the regression fixtures into local/regfix/ (gitignored).

  reg_all.exe       x86 PE32 (image base 0x400000, relocations stripped like
                    the audited retail images), imports kernel32 only
  regdll_a.dll      x86 PE32 DLL, base 0x10000000
  regdll_b.dll      x86 PE32 DLL, base 0x10100000
  reg_all.manifest  lifter manifest (`resume` site of the SEH fixture)

Needs `python -m ziglang` in local/venv. Usage: build.py
"""
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
OUT = os.path.join(ROOT, "local/regfix")
ZIG = [os.path.join(ROOT, "local/venv/bin/python"), "-m", "ziglang", "cc"]
X86 = ["-target", "x86-windows-gnu", "-mcpu=pentium_mmx", "-mmmx", "-O1",
       "-fno-builtin", "-fno-stack-protector", "-fno-asynchronous-unwind-tables",
       "-fno-omit-frame-pointer", "-Wno-unused-label"]
SRCS = ["rt.c", "grp_core.c", "grp_x87.c", "grp_mmx.c", "grp_exc.c",
        "grp_cxx.c", "grp_seh3.c", "grp_lstr.c", "grp_version.c", "grp_loader.c", "grp_dispcall.c", "grp_shlwapi.c", "grp_variant.c",
        "grp_rect.c",
        "grp_compare.c", "grp_dialog.c",        "grp_api.c", "grp_api_crt.c", "grp_crt.c",
        "grp_crt_init.c", "grp_crt_math.c", "grp_crt_stdio.c",
        "grp_crt_misc.c", "reg_main.c"]


def run(cmd):
  print("+", " ".join(cmd))
  env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=os.path.join(ROOT, "local/zigcache"),
             ZIG_LOCAL_CACHE_DIR=os.path.join(ROOT, "local/zigcache"))
  subprocess.run(cmd, check=True, cwd=HERE, env=env)


def msvcrt_eh_lib(out):
  """Import library for the msvcrt exports the fixtures import statically."""
  lib = os.path.join(out, "libmsvcrt_eh.a")
  run(ZIG[:3] + ["dlltool", "-m", "i386", "-d",
                 os.path.join(HERE, "msvcrt_eh.def"), "-l", lib])
  return lib


def strip_relocs(path):
  """RELOCS_STRIPPED + empty base-reloc directory (as on the retail exe)."""
  d = bytearray(open(path, "rb").read())
  pe = struct.unpack_from("<I", d, 0x3c)[0]
  struct.pack_into("<H", d, pe + 22, struct.unpack_from("<H", d, pe + 22)[0] | 1)
  opt = pe + 24
  if struct.unpack_from("<I", d, opt + 92)[0] > 5:
    d[opt + 96 + 40:opt + 96 + 48] = bytes(8)
  open(path, "wb").write(d)


def export_rva(path, name):
  """RVA of a named export of a PE32 file."""
  d = open(path, "rb").read()
  pe = struct.unpack_from("<I", d, 0x3c)[0]
  nsec = struct.unpack_from("<H", d, pe + 6)[0]
  opt = pe + 24
  base = struct.unpack_from("<I", d, opt + 28)[0]
  exp_rva = struct.unpack_from("<I", d, opt + 96)[0]
  secs = []
  sec0 = opt + struct.unpack_from("<H", d, pe + 20)[0]
  for i in range(nsec):
    v, rva, rs, raw = struct.unpack_from("<IIII", d, sec0 + 40 * i + 8)
    secs.append((rva, max(v, rs), raw))

  def off(rva):
    for r, sz, raw in secs:
      if r <= rva < r + sz:
        return rva - r + raw
    raise ValueError(hex(rva))
  e = off(exp_rva)
  n, funcs, names, ords = struct.unpack_from("<IIII", d, e + 24)
  for i in range(n):
    s = struct.unpack_from("<I", d, off(names) + 4 * i)[0]
    nm = d[off(s):d.index(b"\0", off(s))].decode()
    if nm == name:
      o = struct.unpack_from("<H", d, off(ords) + 2 * i)[0]
      return base, struct.unpack_from("<I", d, off(funcs) + 4 * o)[0]
  raise KeyError(name)


def main():
  os.makedirs(OUT, exist_ok=True)
  eh_lib = msvcrt_eh_lib(OUT)
  dll = ["-shared", "-nostdlib", "-lkernel32", "-Wl,--entry=mod_entry@12",
         "-Wl,--no-dynamicbase"]
  for tag, base in (("a", "0x10000000"), ("b", "0x10100000")):
    mod_res = f"{OUT}/dialogs_b.res"
    run(ZIG[:3] + ["rc", "/x", "/d", "MOD_DIALOGEX", "/fo", mod_res,
                   "dialogs.rc"])
    extra = ["cxx_mod.c", eh_lib] if tag == "a" else [mod_res]
    run(ZIG + X86 + [f"-DMOD_{tag.upper()}", "modlib.c", "rt.c", *extra, "-o",
                     f"{OUT}/regdll_{tag}.dll", f"-Wl,--image-base={base}"] + dll)
    strip_relocs(f"{OUT}/regdll_{tag}.dll")
  exe = f"{OUT}/reg_all.exe"
  res = f"{OUT}/reg.res"
  run(ZIG[:3] + ["rc", "/x", "/fo", res, "reg.rc"])
  dialogs = f"{OUT}/dialogs.res"
  run(ZIG[:3] + ["rc", "/x", "/fo", dialogs, "dialogs.rc"])
  run(ZIG + X86 + SRCS + [eh_lib, res, dialogs, "-o", exe, "-nostdlib", "-lkernel32",
                          "-lversion", "-lwinmm", "-loleaut32", "-lshlwapi",
                          "-lntdll", "-luser32", "-ladvapi32", "-lole32",
                          "-Wl,--entry=reg_start", "-Wl,--subsystem,console",
                          "-Wl,--no-dynamicbase", "-Wl,--image-base=0x400000"])
  strip_relocs(exe)
  base, rva = export_rva(exe, "resume_to")
  open(f"{OUT}/reg_all.manifest", "w").write(f"resume {base + rva:08X}\n")
  print("resume site", hex(base + rva))


if __name__ == "__main__":
  sys.exit(main())
