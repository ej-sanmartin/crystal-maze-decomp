#!/usr/bin/env python3
"""Validate, stage and launch a user-supplied Crystal Maze installation.

Examples:
  cmr_launch.py validate /path/to/Crystal\\ Maze
  cmr_launch.py setup-runtime            # macOS only, downloads Wine
  cmr_launch.py stage /path/to/Crystal\\ Maze
  cmr_launch.py register                 # macOS: COM class + typelib
  cmr_launch.py build-helpers            # builds local/tools/regtlb.exe
  cmr_launch.py launch --seconds 60
  cmr_launch.py diagnose local/run/logs/launch.log
  cmr_launch.py regfile "C:\\Games\\Crystal Maze" > webdriver.reg  # Windows
"""

import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import diagnose  # noqa: E402
import validate  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(HERE))
LOCAL = os.path.join(ROOT, "local")


def cmd_validate(args) -> int:
  """Prints the validation report; returns 1 when launch is blocked."""
  report = validate.validate_install(args.install)
  for line in report.errors:
    print("ERROR  ", line)
  for line in report.warnings:
    print("WARNING", line)
  print(f"{len(report.ok_files)} core files match the known build")
  return 0 if report.ok else 1


def cmd_stage(args) -> int:
  """Validates then clones the install into local/run/game."""
  import macos
  if cmd_validate(args) != 0:
    return 1
  result = macos.stage_install(args.install, LOCAL, args.refresh)
  print("stage:", result, macos.paths(LOCAL)["stage"])
  return 0


def cmd_setup_runtime(_args) -> int:
  import macos
  print("runtime:", macos.setup_runtime(LOCAL))
  return 0


def cmd_register(_args) -> int:
  import macos
  macos.register_webdriver(LOCAL)
  print("WebDriver COM class registered in the Wine prefix")
  return 0


def cmd_build_helpers(_args) -> int:
  """Builds regtlb.exe (also needed on Windows to register the typelib)."""
  import helpers
  print("regtlb:", helpers.build_regtlb(LOCAL))
  return 0


def cmd_launch(args) -> int:
  """Launches and prints diagnostics from the resulting log."""
  if sys.platform == "win32":
    import windows
    return windows.launch(args.install)
  import macos
  code = macos.launch(LOCAL, args.seconds, args.debug)
  log = os.path.join(macos.paths(LOCAL)["logs"], "launch.log")
  return _print_findings(log) or (0 if code in (0, 124) else code)


def _print_findings(log_path: str) -> int:
  """Prints diagnose() findings; returns 1 if any is an error."""
  with open(log_path, errors="replace") as handle:
    findings = diagnose.diagnose(handle.read())
  for severity, message in findings:
    print(f"{severity.upper():8}{message}")
  return 1 if any(s == "error" for s, _ in findings) else 0


def cmd_diagnose(args) -> int:
  return _print_findings(args.log)


def cmd_regfile(args) -> int:
  import windows
  sys.stdout.write(windows.regfile_text(args.install))
  return 0


def build_parser() -> argparse.ArgumentParser:
  """Builds the argument parser."""
  parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  sub = parser.add_subparsers(dest="command", required=True)
  for name, func in (("validate", cmd_validate), ("regfile", cmd_regfile)):
    p = sub.add_parser(name)
    p.add_argument("install")
    p.set_defaults(func=func)
  p = sub.add_parser("stage")
  p.add_argument("install")
  p.add_argument("--refresh", action="store_true")
  p.set_defaults(func=cmd_stage)
  p = sub.add_parser("setup-runtime")
  p.set_defaults(func=cmd_setup_runtime)
  p = sub.add_parser("register")
  p.set_defaults(func=cmd_register)
  p = sub.add_parser("build-helpers")
  p.set_defaults(func=cmd_build_helpers)
  p = sub.add_parser("launch")
  p.add_argument("--install", default=None,
                 help="Windows only: install directory")
  p.add_argument("--seconds", type=int, default=None)
  p.add_argument("--debug", default="err+all")
  p.set_defaults(func=cmd_launch)
  p = sub.add_parser("diagnose")
  p.add_argument("log")
  p.set_defaults(func=cmd_diagnose)
  return parser


def main(argv=None) -> int:
  args = build_parser().parse_args(argv)
  return args.func(args)


if __name__ == "__main__":
  sys.exit(main())
