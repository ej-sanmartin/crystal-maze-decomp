#!/usr/bin/env python3
"""Lifts your own copy of the game and runs it natively, for diagnostics.

Local only: the copy, the lifted code, the binaries and the reports all stay
under local/ (gitignored) and are never bundled. The installed game is only
read. Nothing is patched; the one change to the copy is UPX decompression of
Maze.exe. Protection (wtap.dll, WLD3 payloads) is left alone.

Usage:
  cmr_game.py stage [--install DIR]   copy the game to local/game/root
  cmr_game.py build                   lift and build local/build/.../maze
  cmr_game.py run [--preflight] [--input-log] [--timeout S]
  cmr_game.py stress [--runs N]       load level 1 repeatedly, count crashes

Prerequisites: `cmr_native.py setup`, `cmr_launch.py setup-runtime` (for
msvcp60.dll and atl.dll), `brew install upx`, and Ghidra exports of the game's modules
(tools/analysis/ghidra.sh import) for complete function coverage.
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
for d in ("tools/recomp", "tools/launch", "tools/native"):
  sys.path.insert(0, os.path.join(ROOT, d))
import census_data  # noqa: E402
import census_pe  # noqa: E402
import cmr_recomp as R  # noqa: E402
import validate  # noqa: E402

GAME = os.path.join(R.LOCAL, "game")
COPY = os.path.join(GAME, "root")
INSTALL = os.path.join(R.LOCAL, "original/Crystal Maze")
EXPORTS = os.path.join(R.LOCAL, "analysis/ghidra_export")
# Windows DLLs the game imports and the runtime has no HLE for, lifted from
# the reference runtime's Wine (its archive is pinned by SHA-256 in
# tools/launch/macos.py).
WINE_DIR = os.path.join(
    R.LOCAL, "tools/cx-runtime/wswine.bundle/lib/wine/i386-windows")
WINE_DLLS = ["msvcp60.dll", "atl.dll"]
# The DLLs the reference run loads from the game directory. SaveFileDLL is
# never loaded there and shares msvcp60's base; wtap.dll is protection.
MODULES = ["WebDriver/" + n + ".dll" for n in (
    "webdriver", "wdengine", "actorobject", "ObjectBundle", "Sound", "dx7drv",
    "dx5drv")] + WINE_DLLS
# Preferred ranges that overlap another module's (dx7drv, msvcp60) are moved,
# as the Windows loader would.
BASES = {"WebDriver/dx5drv.dll": 0x68000000, "atl.dll": 0x69000000}
LIBS = ["recomp_d3d7", "recomp_dsound", "recomp_dinput8", "recomp_ucrt"]
HOST = ["experiments/game_host/game_main.cpp"]
SOURCES = ["experiments/native_app/" + n + ".cpp"
           for n in ("app_log", "app_diag", "app_report")]


def cmd_stage(args):
  """Copies the validated install, unpacks the copy and adds Wine's DLLs."""
  report = validate.validate_install(args.install)
  if not report.ok:
    sys.exit(f"not a supported install: {args.install}\n{report}")
  wine = [os.path.join(WINE_DIR, n) for n in WINE_DLLS]
  if not all(os.path.exists(p) for p in wine):
    sys.exit("Wine DLLs missing: run "
             "`python3 tools/launch/cmr_launch.py setup-runtime`")
  if not shutil.which("upx"):
    sys.exit("upx missing: brew install upx")
  if os.path.exists(COPY):
    sys.exit(f"{COPY} exists; remove it to stage again")
  shutil.copytree(args.install, COPY)
  R.sh(["upx", "-q", "-d", os.path.join(COPY, "Maze.exe")])
  for path in wine:
    shutil.copy(path, COPY)
  print("staged:", COPY)


def functions_of(image):
  """Ghidra's function list of exactly this image (by SHA-256), or None."""
  sha = validate.sha256_file(image)
  for name in sorted(os.listdir(EXPORTS) if os.path.isdir(EXPORTS) else []):
    path = os.path.join(EXPORTS, name, "program.tsv")
    if os.path.exists(path) and f"sha256\t{sha}" in open(path).read():
      return census_pe.ghidra_functions(os.path.join(EXPORTS, name))
  return None


def cmd_build(_args):
  """Lifts the staged modules and builds the diagnostic host."""
  if not os.path.isdir(COPY):
    sys.exit("nothing staged: run `cmr_game.py stage`")
  exe = os.path.join(COPY, "Maze.exe")
  modules = [os.path.join(COPY, m) for m in MODULES]
  functions = {}
  for image in [exe] + modules:
    found = functions_of(image)
    if found:
      functions[image] = found
    else:
      print(f"note: no Ghidra export for {os.path.basename(image)}; only its "
            "exports and discovered calls are lifted")
  R.lift_app("maze", exe, modules, LIBS, functions=functions,
             main=os.path.join(ROOT, HOST[0]),
             sources=[os.path.join(ROOT, s) for s in SOURCES],
             dll_names=MODULES, bases=BASES, track_eip=True)
  R.cmd_build(argparse.Namespace(apps=["maze"]))
  census_data.write(os.path.join(GAME, "data"))


def cmd_run(args):
  """Runs the built host once; returns its exit code (124 on timeout)."""
  host = os.path.join(R.HOST_BUILD, "maze")
  if not os.path.exists(host):
    sys.exit("not built: run `cmr_game.py build`")
  cmd = [host, "--log-dir", os.path.join(GAME, "logs"), "--data-dir",
         os.path.join(GAME, "data")] + (["--preflight"] if args.preflight
                                        else []) + [COPY]
  # Saves, the registry and the file overlay stay under local/ too.
  env = dict(os.environ, XDG_DATA_HOME=os.path.join(GAME, "userdata"))
  if args.input_log:
    env["CMRGAME_INPUT_LOG"] = "1"
  try:
    return subprocess.run(cmd, env=env,
                          timeout=args.timeout or None).returncode
  except subprocess.TimeoutExpired:
    print(f"still running after {args.timeout} s: stopped. See "
          f"{GAME}/logs and {env['XDG_DATA_HOME']}")
    return 124


def cmd_stress(args):
  """Loads level 1 `args.runs` times (background, silent, scripted input)
  and counts how each run ends: the level running when the run is stopped,
  a crash, or neither. Returns 0 only if every run loaded."""
  host = os.path.join(R.HOST_BUILD, "maze")
  out = os.path.join(GAME, "stress")
  os.makedirs(out, exist_ok=True)
  env = dict(os.environ, XDG_DATA_HOME=os.path.join(GAME, "userdata"),
             CMRGAME_BACKGROUND="1", CMRGAME_INPUT_LOG="1",
             CMRGAME_TEST_INPUT=os.path.join(HERE, "level_load.txt"),
             SDL_AUDIO_DRIVER="dummy")
  cmd = [host, "--log-dir", os.path.join(GAME, "logs"), "--data-dir",
         os.path.join(GAME, "data"), COPY]
  counts = {"loaded": 0, "crash": 0, "stalled": 0}
  for run in range(1, args.runs + 1):
    log = os.path.join(out, f"run_{run:03}.log")
    with open(log, "w") as f:
      try:
        code = subprocess.run(cmd, env=env, stdout=f, stderr=f,
                              timeout=48).returncode
      except subprocess.TimeoutExpired:
        code = None
    with open(log, errors="replace") as f:
      started = "guest dinput keyboard acquired" in f.read()
    end = "crash" if code is not None else "loaded" if started else "stalled"
    counts[end] += 1
    print(f"run {run}/{args.runs}: {end}"
          + (f" (exit {code}, {log})" if code is not None else ""), flush=True)
  print(", ".join(f"{k} {v}" for k, v in counts.items()))
  return 0 if counts["loaded"] == args.runs else 1


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  sub = ap.add_subparsers(dest="cmd", required=True)
  p = sub.add_parser("stage")
  p.add_argument("--install", default=INSTALL)
  sub.add_parser("build")
  p = sub.add_parser("run")
  p.add_argument("--preflight", action="store_true",
                 help="load and check imports; run no game code")
  p.add_argument("--input-log", action="store_true",
                 help="log input and window events while the game has focus")
  p.add_argument("--timeout", type=int, default=120,
                 help="seconds before the run is stopped; 0 for no limit")
  p = sub.add_parser("stress")
  p.add_argument("--runs", type=int, default=20)
  args = ap.parse_args()
  return globals()["cmd_" + args.cmd](args) or 0


if __name__ == "__main__":
  sys.exit(main())
