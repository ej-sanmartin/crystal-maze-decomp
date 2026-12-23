#!/usr/bin/env python3
"""Drives the x86recomp evaluation: setup, lift, build and run lifted apps.

Everything third-party or derived stays under local/ (gitignored):
  local/third_party/recomp/<name>   pinned clones (tools/recomp/pins.json)
  local/build/recomp/x86recomp      upstream standalone build (+ ctest)
  local/build/recomp_host           our host project (experiments/recomp_host)
  local/recomp/<app>/               symbols stub, lifter output, registry

Usage:
  cmr_recomp.py setup [--no-tests]
  cmr_recomp.py lift <app> <exe> [--module <dll> ...] [--libs L1,L2]
                 [--manifest FILE]
  cmr_recomp.py build [<app> ...]
  cmr_recomp.py run <app> <guest args...>
  cmr_recomp.py ref <exe> --out FILE [guest args]   (Wine reference run)
  cmr_recomp.py diff <app> --reference FILE [--guest-args A ...]  (run + difftest)
  cmr_recomp.py lifter <args...>        (raw recomp_lift)
"""
import argparse
import json
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
LOCAL = os.path.join(ROOT, "local")
sys.path.insert(0, os.path.join(ROOT, "tools/binary_inspection"))
sys.path.insert(0, os.path.join(ROOT, "tools/launch"))
import helpers  # noqa: E402
from pe import parse_pe  # noqa: E402
from pe_tables import read_exports  # noqa: E402

PINS = json.load(open(os.path.join(HERE, "pins.json")))
FW = os.path.join(LOCAL, "third_party/recomp/x86recomp")
FW_BUILD = os.path.join(LOCAL, "build/recomp/x86recomp")
HOST_SRC = os.path.join(ROOT, "experiments/recomp_host")
HOST_BUILD = os.path.join(LOCAL, "build/recomp_host")
APP_DIR = os.path.join(LOCAL, "recomp")
REGISTRY = os.path.join(APP_DIR, "apps.json")
APPS_CMAKE = os.path.join(APP_DIR, "apps.cmake")
LLVM = "/opt/homebrew/opt/llvm@22"
COMMON = ["-G", "Ninja", "-DCMAKE_BUILD_TYPE=RelWithDebInfo",
          "-DCMAKE_C_COMPILER=clang", "-DCMAKE_CXX_COMPILER=clang++",
          "-DCMAKE_PREFIX_PATH=/opt/homebrew", f"-DRECOMP_LLVM_ROOT={LLVM}"]


def sh(cmd, cwd=None, check=True, **kw):
  """Runs a command, echoing it. Returns the CompletedProcess."""
  print("+", " ".join(str(c) for c in cmd), flush=True)
  return subprocess.run(cmd, cwd=cwd, check=check, **kw)


def lifter():
  return os.path.join(FW_BUILD, "tools/lifter/recomp_lift")


def load_registry():
  if os.path.exists(REGISTRY):
    return json.load(open(REGISTRY))
  return {}


def save_registry(reg):
  os.makedirs(APP_DIR, exist_ok=True)
  json.dump(reg, open(REGISTRY, "w"), indent=2, sort_keys=True)
  lines = []
  for name, a in sorted(reg.items()):
    lines.append("cmr_add_app(NAME %s GEN_DIR \"%s\" DLLS \"%s\" LIBS \"%s\")" %
                 (name, a["gen"], ";".join(a["dlls"]), ";".join(a["libs"])))
  open(APPS_CMAKE, "w").write("\n".join(lines) + "\n")


def patches():
  d = os.path.join(HERE, "patches")
  return sorted(os.path.join(d, p) for p in os.listdir(d) if p.endswith(".patch"))


GIT_ID = ["-c", "user.name=cmr-research", "-c",
          "user.email=noreply@example.invalid"]


def apply_patches():
  """Puts the clone on branch `cmr` = pin + tools/recomp/patches (git am).

  An existing `cmr` branch is kept as is: it may hold newer work than the
  exported patches (see `export-patches`)."""
  pin = PINS["frameworks"]["x86recomp"]["rev"]
  have = subprocess.run(["git", "rev-parse", "--verify", "--quiet", "cmr"],
                        cwd=FW, capture_output=True).returncode == 0
  if have:
    n = subprocess.check_output(["git", "rev-list", "--count",
                                 f"{pin}..cmr"], cwd=FW, text=True).strip()
    sh(["git", "checkout", "--quiet", "cmr"], cwd=FW)
    print(f"branch cmr kept: {n} commits over the pin")
    return
  sh(["git", "checkout", "--quiet", "-b", "cmr", pin], cwd=FW)
  for p in patches():
    sh(["git"] + GIT_ID + ["am", "--quiet", p], cwd=FW)


def cmd_export_patches(_args):
  """Regenerates tools/recomp/patches from the commits of branch `cmr`."""
  pin = PINS["frameworks"]["x86recomp"]["rev"]
  for p in patches():
    os.remove(p)
  sh(["git", "format-patch", "--quiet", "--no-signature", "-o",
      os.path.join(HERE, "patches"), f"{pin}..cmr"], cwd=FW)


BREW = "cmake ninja llvm@22 sdl3 ffmpeg pkg-config glslang spirv-cross"


def missing_tools():
  """Returns the build prerequisites that are not on this machine."""
  missing = [t for t in ("git", "cmake", "ninja", "pkg-config", "clang")
             if not shutil.which(t)]
  if not os.path.isdir(LLVM):
    missing.append("llvm@22")
  return missing


def cmd_setup(args):
  """Creates everything under local/ that a build needs: the Zig venv, the
  pinned x86recomp clone with our patches, and the lifter."""
  missing = missing_tools()
  if missing:
    sys.exit(f"missing: {', '.join(missing)}. Install with: brew install {BREW}")
  for step in helpers.venv_steps(LOCAL):
    sh(step)
  os.makedirs(os.path.dirname(FW), exist_ok=True)
  pin = PINS["frameworks"]["x86recomp"]
  if not os.path.isdir(FW):
    sh(["git", "clone", pin["url"], FW])
  sh(["git", "fetch", "--quiet", "--tags", "origin"], cwd=FW, check=False)
  apply_patches()
  sh(["cmake", "-S", FW, "-B", FW_BUILD] + COMMON)
  sh(["cmake", "--build", FW_BUILD, "-j8"])
  if not args.no_tests:
    sh(["ctest", "--output-on-failure", "-j4"], cwd=FW_BUILD)


def stub_symbols(d, image):
  """Symbols for one module: no Ghidra export, but every PE export is a
  function entry (the lifter reads exports.tsv, not the export table)."""
  os.makedirs(d, exist_ok=True)
  for t in ("functions", "jumptables"):
    open(os.path.join(d, t + ".tsv"), "w").write("header\n")
  pe = parse_pe(open(image, "rb").read())
  with open(os.path.join(d, "exports.tsv"), "w") as f:
    f.write("va\tkind\tordinal\tname\n")
    for ordinal, name, rva in read_exports(pe):
      f.write("%08X\tfunc\t%d\t%s\n" % (pe.image_base + rva, ordinal, name))


def cmd_lift(args):
  app = os.path.join(APP_DIR, args.app)
  gen = os.path.join(app, "gen")
  shutil.rmtree(gen, ignore_errors=True)
  empty = os.path.join(app, "empty.manifest")
  os.makedirs(app, exist_ok=True)
  open(empty, "w").write("")
  images = [args.exe] + args.module
  syms = []
  for img in images:
    d = os.path.join(app, "symbols", os.path.basename(img))
    stub_symbols(d, img)
    syms.append(d)
  manifest = args.manifest
  if not manifest or not os.path.exists(manifest):
    manifest = empty
  cmd = [lifter(), "--exe", args.exe, "--symbols", syms[0], "--manifest",
         manifest]
  for dll, d in zip(args.module, syms[1:]):
    cmd += ["--module", dll, "--symbols", d, "--manifest", empty]
  if args.track_eip:
    cmd.append("--track-eip")
  cmd += ["--out", gen]
  sh(cmd)
  reg = load_registry()
  reg[args.app] = {
      "exe": os.path.abspath(args.exe), "gen": gen,
      "dlls": [os.path.basename(d) for d in args.module],
      "libs": [x for x in args.libs.split(",") if x]}
  save_registry(reg)


def cmd_build(args):
  reg = load_registry()
  save_registry(reg)
  deps = os.path.join(FW_BUILD, "_deps")
  extra = [f"-DFETCHCONTENT_SOURCE_DIR_{n.upper()}={deps}/{n}-src"
           for n in ("zydis", "softfloat", "coremath")]
  sh(["cmake", "-S", HOST_SRC, "-B", HOST_BUILD] + COMMON + extra +
     [f"-DX86RECOMP_DIR={FW}", f"-DCMR_APPS_FILE={APPS_CMAKE}"])
  sh(["cmake", "--build", HOST_BUILD, "-j8", "--target"] +
     (args.apps or sorted(reg)))


def game_args(app, rest):
  """The host takes `<exe> [game_dir [args]]`: guest args need the dir."""
  return [os.path.dirname(app["exe"])] + rest if rest else []


def cmd_run(args):
  reg = load_registry()
  a = reg[args.app]
  exe = os.path.join(HOST_BUILD, args.app)
  env = dict(os.environ)
  env.setdefault(args.app.upper() + "_BACKGROUND", "1")
  return subprocess.run([exe, a["exe"]] + game_args(a, args.rest),
                        env=env).returncode


def cmd_ref(args):
  """Runs the original x86 PE under Wine (tools/analysis/wine_run.py)."""
  os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
  cmd = [sys.executable, os.path.join(ROOT, "tools/analysis/wine_run.py"),
         "--timeout", str(args.timeout), "--out", args.out, args.exe] + args.rest
  return subprocess.run(cmd).returncode


def cmd_diff(args):
  """Runs the native build, then difftest.py against a reference file."""
  reg = load_registry()
  a = reg[args.app]
  out = os.path.join(APP_DIR, args.app)
  env = dict(os.environ)
  env.setdefault(args.app.upper() + "_BACKGROUND", "1")
  with open(os.path.join(out, "native.txt"), "w") as so, \
       open(os.path.join(out, "native.err"), "w") as se:
    rc = subprocess.run([os.path.join(HOST_BUILD, args.app), a["exe"]] +
                        game_args(a, args.rest), env=env, stdout=so, stderr=se,
                        timeout=args.timeout).returncode
  cmd = [sys.executable, os.path.join(HERE, "difftest.py"), "--reference",
         args.reference, "--candidate", os.path.join(out, "native.txt"),
         "--stderr", os.path.join(out, "native.err"), "--exit-code", str(rc),
         "--label", args.app, "--json", os.path.join(out, "diff.json"),
         "--md", os.path.join(out, "diff.md")] + args.extra
  return subprocess.run(cmd).returncode


def cmd_lifter(args):
  return subprocess.run([lifter()] + args.rest).returncode


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  sub = ap.add_subparsers(dest="cmd", required=True)
  p = sub.add_parser("setup")
  p.add_argument("--no-tests", action="store_true")
  sub.add_parser("export-patches")
  p = sub.add_parser("lift")
  p.add_argument("app")
  p.add_argument("exe")
  p.add_argument("--module", action="append", default=[])
  p.add_argument("--libs", default="")
  p.add_argument("--manifest")
  p.add_argument("--track-eip", action="store_true",
                 help="lifter: report the faulting EIP of access violations")
  p = sub.add_parser("build")
  p.add_argument("apps", nargs="*")
  p = sub.add_parser("ref")
  p.add_argument("exe")
  p.add_argument("--out", required=True)
  p.add_argument("--timeout", type=int, default=300)
  p.add_argument("rest", nargs=argparse.REMAINDER)
  p = sub.add_parser("diff")
  p.add_argument("app")
  p.add_argument("--reference", required=True)
  p.add_argument("--timeout", type=int, default=300)
  p.add_argument("--extra", nargs="*", default=[],
                 help="extra difftest.py arguments")
  p.add_argument("--guest-args", dest="rest", nargs="*", default=[])
  for n in ("run", "lifter"):
    p = sub.add_parser(n)
    if n == "run":
      p.add_argument("app")
    p.add_argument("rest", nargs=argparse.REMAINDER)
  args = ap.parse_args()
  return globals()["cmd_" + args.cmd.replace("-", "_")](args) or 0


if __name__ == "__main__":
  sys.exit(main())
