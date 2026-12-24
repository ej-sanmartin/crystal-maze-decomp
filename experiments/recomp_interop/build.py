#!/usr/bin/env python3
"""Builds the loader/interop fixtures into local/interop/ (gitignored).

  interop.exe   x86 PE32, base 0x400000, relocations stripped
  idep_b.dll    dependency: data + function exports, logs DllMain order
  idep_a.dll    imports idep_b (functions and a data symbol)
  fwd.dll       forwarded exports into idep_b (by name and ordinal)
  ifail.dll     DllMain refuses to attach (loaded dynamically)
  isrv.dll      in-process COM server (registers itself; oleaut32 by ordinal)

Import libraries come from the linker (--out-implib) or dlltool .def files.
Needs `python -m ziglang` in local/venv. Usage: build.py
"""
import glob
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "../recomp_fixtures"))
import build as fx  # noqa: E402  (shared toolchain helpers)

OUT = os.path.join(fx.ROOT, "local/interop")
DLL = ["-shared", "-nostdlib", "-lkernel32", "-Wl,--entry=mod_entry@12",
       "-Wl,--no-dynamicbase"]
# name: (define, image base, import libs)
DLLS = {
    "idep_b": ("MOD_B", "0x10100000", []),
    "idep_a": ("MOD_A", "0x10000000", ["idep_b"]),
    "ifail": ("MOD_FAIL", "0x10300000", ["idep_b"]),
    # Imports a name idep_b does not export; loaded only by fail_ghost.
    "ighost": ("MOD_GHOST", "0x10500000", ["ghost"]),
}
# The COM server is built from its own source, with oleaut32 by ordinal.
ISRV_LIBS = ["-lole32", "-ladvapi32", os.path.join(HERE, "isrv.def")]


def dll_lib(out, name):
  return os.path.join(out, f"lib{name}.a")


def def_lib(out, name, deffile):
  """Import library for the functions/data listed in a .def file."""
  lib = os.path.join(out, f"lib{name}.a")
  fx.run(fx.ZIG[:3] + ["dlltool", "-m", "i386", "-k", "-d",
                       os.path.join(HERE, deffile), "-l", lib])
  return lib


def main():
  os.makedirs(OUT, exist_ok=True)
  fx.OUT = OUT
  def_lib(OUT, "ghost", "ghost.def")
  for name, (define, base, deps) in DLLS.items():
    fx.run(fx.ZIG + fx.X86 + [f"-D{define}", os.path.join(HERE, "imod.c"),
                              os.path.join(fx.HERE, "rt.c"), "-o",
                              f"{OUT}/{name}.dll", f"-Wl,--image-base={base}",
                              f"-Wl,--out-implib,{dll_lib(OUT, name)}"] +
           [dll_lib(OUT, d) for d in deps] + DLL)
    fx.strip_relocs(f"{OUT}/{name}.dll")
  # Forwarder DLL: exports forwarded by the linker from fwd.def, plus one
  # real function so the image has a .text section.
  fx.run(fx.ZIG + fx.X86 + [os.path.join(HERE, "fwd.def"),
                            os.path.join(HERE, "fwd_stub.c"), "-o",
                            f"{OUT}/fwd.dll", "-Wl,--image-base=0x10200000",
                            f"-Wl,--out-implib,{dll_lib(OUT, 'fwd')}",
                            dll_lib(OUT, "idep_b"), "-shared", "-nostdlib",
                            "-Wl,--entry=mod_entry@12", "-Wl,--no-dynamicbase"])
  fx.strip_relocs(f"{OUT}/fwd.dll")
  isrv_res = f"{OUT}/isrv.res"
  fx.run(fx.ZIG[:3] + ["rc", "/x", "/fo", isrv_res,
                       os.path.join(HERE, "isrv.rc")])
  fx.run(fx.ZIG + fx.X86 + [os.path.join(HERE, "isrv.c"), isrv_res,
                            os.path.join(fx.HERE, "rt.c"), "-o", f"{OUT}/isrv.dll",
                            "-Wl,--image-base=0x10400000",
                            def_lib(OUT, "isrv_oleaut", "isrv_imports.def")] +
         ISRV_LIBS + DLL)
  fx.strip_relocs(f"{OUT}/isrv.dll")
  libs = [dll_lib(OUT, n) for n in ("idep_a", "idep_b", "fwd")]
  libs.append(def_lib(OUT, "oleaut_names", "oleaut32_names.def"))
  libs += [def_lib(OUT, "unmodelled", "unmodelled.def"),
           def_lib(OUT, "ntdlldata", "ntdll_data.def"),
           def_lib(OUT, "shell32fn", "shell32_fn.def"),
           def_lib(OUT, "msvcrtio", "msvcrt_io.def")]
  exe = f"{OUT}/interop.exe"
  inc = glob.glob(os.path.join(fx.ROOT, "local/venv/lib/python*/site-packages/"
                               "ziglang/lib/libc/include/any-windows-any"))[0]
  fx.run(fx.ZIG + fx.X86 + ["-isystem", inc, os.path.join(HERE, "imp_main.c"),
                            os.path.join(HERE, "grp_dd1.c"),
                            os.path.join(HERE, "grp_dd_child.c"),
                            os.path.join(HERE, "grp_sync.c"),
                            os.path.join(HERE, "grp_inp.c"),
                            os.path.join(HERE, "grp_integ.c"),
                            os.path.join(HERE, "grp_com.c"),
                            os.path.join(HERE, "grp_tlb.c"),
                            os.path.join(HERE, "grp_tlb_func.c"),
                            os.path.join(HERE, "grp_fail.c"),
                            os.path.join(HERE, "grp_win.c"),
                            os.path.join(HERE, "grp_winfocus.c"),
                            os.path.join(HERE, "grp_acm.c"),
                            os.path.join(HERE, "grp_shell.c"),
                            os.path.join(HERE, "grp_shellexec.c"),
                            os.path.join(HERE, "grp_turn.c"),
                            os.path.join(fx.HERE, "rt.c"), *libs, "-o", exe,
                            "-nostdlib", "-lkernel32",
                            "-lole32", "-ladvapi32", "-luser32", "-lddraw", "-ldinput",
                            "-lshell32", "-lwinmm", "-lgdi32", "-lmsacm32", "-ldsound",
                            "-Wl,--entry=interop_start", "-Wl,--subsystem,console",
                            "-Wl,--no-dynamicbase", "-Wl,--image-base=0x400000"])
  fx.strip_relocs(exe)
  open(f"{OUT}/interop.manifest", "w").write("")
  # The type library is committed: only Wine's CreateTypeLib2 can write one,
  # and `regress.py --refresh interop` regenerates it with tlbgen.exe.
  shutil.copyfile(os.path.join(HERE, "isrv.tlb"), f"{OUT}/isrv.tlb")
  # Wine-only helper that writes isrv.tlb (regress.py --refresh runs it).
  fx.run(fx.ZIG + fx.X86 + ["-isystem", inc, os.path.join(HERE, "tlbgen.c"), "-o",
                            f"{OUT}/tlbgen.exe", "-nostdlib", "-lkernel32",
                            "-lole32", "-loleaut32",
                            "-Wl,--entry=tlbgen_start", "-Wl,--subsystem,console",
                            "-Wl,--no-dynamicbase"])


if __name__ == "__main__":
  sys.exit(main())
