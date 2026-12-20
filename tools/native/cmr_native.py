#!/usr/bin/env python3
"""Builds, runs and inspects the native macOS (arm64) application.

  build [--config Debug|Release] [--track-eip] [--clean-guest]
        guest images -> lift -> compat data -> CMake -> CMRNative.app
  run   [--config C] [--open] [app args...]      launch (terminal or Finder)
  verify [--config C]       architecture, dependencies, signature, paths
  symbolicate CRASH.txt [--config C]            resolve a crash report
  lldb  [--config C] [app args...]              launch under LLDB
  test  [--config C]        smoke tests of the built app

Output: local/build/native/<Config>/CMRNative.app (+ symbols/, dSYMs).
Everything lives under local/ (gitignored). Needs `cmr_recomp.py setup`
once (the x86recomp checkout, patches and the lifter) and local/venv with
ziglang (the guest images are cross-compiled x86 fixtures).
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
sys.path.insert(0, os.path.join(ROOT, "tools/recomp"))
import cmr_recomp as R  # noqa: E402
import census_data  # noqa: E402

SRC = os.path.join(ROOT, "experiments/native_app")
NATIVE = os.path.join(ROOT, "local/native")
GUEST = os.path.join(NATIVE, "guest")
GEN = os.path.join(NATIVE, "gen")
DLLS = ["synth_geo.dll", "synth_io.dll"]
# The integrated app: the interop guest (experiments/recomp_interop).
GUEST_INTEG = os.path.join(NATIVE, "guest-integ")
GEN_INTEG = os.path.join(NATIVE, "gen-integ")
INTEG_DLLS = ["idep_a.dll", "idep_b.dll", "fwd.dll", "ifail.dll", "isrv.dll"]
INTEG_FILES = ["interop.exe", "interop.manifest", "isrv.tlb"] + INTEG_DLLS
CONFIGS = ("Debug", "Release")


def build_dir(config):
  return os.path.join(ROOT, "local/build/native", config)


def app_path(config):
  return os.path.join(build_dir(config), "CMRNative.app")


def exe_path(config):
  return os.path.join(app_path(config), "Contents/MacOS/cmr-native")


def build_guest(clean):
  """Builds the synthetic x86 guest (this repo's own fixtures)."""
  exe = os.path.join(GUEST, "synth.exe")
  newest = max(os.path.getmtime(os.path.join(ROOT, "experiments", d, f))
               for d in ("recomp_synth", "recomp_fixtures")
               for f in os.listdir(os.path.join(ROOT, "experiments", d))
               if f.endswith((".c", ".h", ".py")))
  if clean or not os.path.exists(exe) or os.path.getmtime(exe) < newest:
    py = os.path.join(ROOT, "local/venv/bin/python")
    R.sh([py if os.path.exists(py) else sys.executable,
          os.path.join(ROOT, "experiments/recomp_synth/build.py")],
         env=dict(os.environ, SYNTH_OUT="local/native/guest"), cwd=ROOT)


def lift(track_eip, guest=GUEST, exe="synth.exe", dlls=DLLS, gen=GEN,
         manifest="synth.manifest"):
  """Lifts a guest unless the output is current (same inputs and flags)."""
  stamp = os.path.join(gen, ".lift.json")
  images = [os.path.join(guest, exe)] + [os.path.join(guest, d) for d in dlls]
  want = {"track_eip": track_eip,
          "mtimes": [os.path.getmtime(i) for i in images],
          "lifter": os.path.getmtime(R.lifter())}
  if os.path.exists(stamp) and json.load(open(stamp)) == want:
    return
  empty = os.path.join(NATIVE, "empty.manifest")
  open(empty, "w").write("")
  syms = []
  for img in images:
    d = os.path.join(NATIVE, "symbols", os.path.basename(img))
    R.stub_symbols(d, img)
    syms.append(d)
  cmd = [R.lifter(), "--exe", images[0], "--symbols", syms[0], "--manifest",
         os.path.join(guest, manifest)]
  for dll, d in zip(images[1:], syms[1:]):
    cmd += ["--module", dll, "--symbols", d, "--manifest", empty]
  if track_eip:
    cmd.append("--track-eip")
  R.sh(cmd + ["--out", gen])
  os.makedirs(gen, exist_ok=True)
  json.dump(want, open(stamp, "w"))


def build_integ_guest():
  """Builds the integrated app's guest (the interop fixtures) and stages
  it. The type library comes from `regress.py --refresh interop` (Wine's
  CreateTypeLib2 writes it)."""
  py = os.path.join(ROOT, "local/venv/bin/python")
  R.sh([py if os.path.exists(py) else sys.executable,
        os.path.join(ROOT, "experiments/recomp_interop/build.py")], cwd=ROOT)
  src = os.path.join(ROOT, "local/interop")
  if not os.path.exists(os.path.join(src, "isrv.tlb")):
    sys.exit("local/interop/isrv.tlb missing: run "
             "python3 tools/recomp/regress.py --refresh interop once")
  os.makedirs(GUEST_INTEG, exist_ok=True)
  for f in INTEG_FILES:
    shutil.copy2(os.path.join(src, f), os.path.join(GUEST_INTEG, f))


def cmd_build(args):
  os.makedirs(NATIVE, exist_ok=True)
  build_guest(args.clean_guest)
  lift(args.track_eip)
  build_integ_guest()
  lift(True, GUEST_INTEG, "interop.exe", INTEG_DLLS, GEN_INTEG,
       "interop.manifest")
  bdir = build_dir(args.config)
  data = os.path.join(bdir, "data")
  print("compat data:", *census_data.write(data))
  deps = os.path.join(R.FW_BUILD, "_deps")
  extra = [f"-DFETCHCONTENT_SOURCE_DIR_{n.upper()}={deps}/{n}-src"
           for n in ("zydis", "softfloat", "coremath")]
  common = [c for c in R.COMMON if "CMAKE_BUILD_TYPE" not in c]
  R.sh(["cmake", "-S", SRC, "-B", bdir] + common +
       [f"-DCMAKE_BUILD_TYPE={args.config}", f"-DX86RECOMP_DIR={R.FW}",
        f"-DCMR_NATIVE_GEN_DIR={GEN}", f"-DCMR_NATIVE_GUEST_DIR={GUEST}",
        f"-DCMR_NATIVE_DATA_DIR={data}",
        f"-DCMR_NATIVE_INTEG_GEN_DIR={GEN_INTEG}",
        f"-DCMR_NATIVE_INTEG_GUEST_DIR={GUEST_INTEG}"] + extra)
  R.sh(["cmake", "--build", bdir, "-j8"])
  print("\nbuilt:", app_path(args.config))
  print("run:  python3 tools/native/cmr_native.py run --config", args.config)


def cmd_run(args):
  if not os.path.exists(exe_path(args.config)):
    sys.exit("not built: python3 tools/native/cmr_native.py build --config " + args.config)
  if args.open:
    return subprocess.run(["open", "-W", "-n", app_path(args.config), "--args"] +
                          args.rest).returncode
  return subprocess.run([exe_path(args.config)] + args.rest).returncode


def cmd_lldb(args):
  init = os.path.join(HERE, "lldbinit")
  os.execvp("lldb", ["lldb", "-s", init, "-o", "run", exe_path(args.config), "--"] + args.rest)


def cmd_verify(args):
  from verify import verify_app
  return verify_app(app_path(args.config), exe_path(args.config))


def cmd_symbolicate(args):
  from symbolicate import symbolicate
  syms = os.path.join(build_dir(args.config), "symbols")
  print(symbolicate(open(args.crash).read(), syms))


def cmd_test(args):
  from smoke import run_smoke
  return run_smoke(exe_path(args.config), args.config)


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  sub = ap.add_subparsers(dest="cmd", required=True)
  for name in ("build", "run", "verify", "symbolicate", "lldb", "test"):
    p = sub.add_parser(name)
    p.add_argument("--config", choices=CONFIGS, default="Release")
    if name == "build":
      p.add_argument("--track-eip", action="store_true",
                     help="lift with --track-eip: crash reports name the guest EIP")
      p.add_argument("--clean-guest", action="store_true")
    if name == "run":
      p.add_argument("--open", action="store_true", help="launch through LaunchServices")
    if name == "symbolicate":
      p.add_argument("crash")
  args, extra = ap.parse_known_args()
  if args.cmd in ("run", "lldb"):
    args.rest = [a for a in extra if a != "--"]  # everything else is the app's
  elif extra:
    ap.error("unrecognized arguments: " + " ".join(extra))
  sys.path.insert(0, HERE)
  return globals()["cmd_" + args.cmd](args) or 0


if __name__ == "__main__":
  sys.exit(main())
