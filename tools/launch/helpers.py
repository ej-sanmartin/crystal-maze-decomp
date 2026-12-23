"""Builds the small original helper programs the launcher needs.

`regtlb.exe` registers the type library embedded in `webdriver.dll`. The
control raises its events (including the per-frame tick the game depends on)
through COM interfaces described by that library, so without registration
the events are never delivered and the game stays on a black screen.

Everything is built into the gitignored `local/` tree with a pinned Zig
toolchain installed from PyPI into `local/venv`.
"""

import os
import subprocess
import sys
from typing import Callable, Dict, List

ZIG_PACKAGE = "ziglang==0.17.1"
SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                      "regtlb", "regtlb.c")


def helper_paths(local: str) -> Dict[str, str]:
  """Returns the venv python and the regtlb.exe output path."""
  venv = os.path.join(local, "venv")
  python = os.path.join(venv, "Scripts" if os.name == "nt" else "bin",
                        "python" + (".exe" if os.name == "nt" else ""))
  return {"venv": venv, "python": python,
          "regtlb": os.path.join(local, "tools", "regtlb.exe")}


def compile_command(python: str, source: str, out: str) -> List[str]:
  """Returns the zig command that builds the 32-bit regtlb.exe."""
  return [python, "-m", "ziglang", "cc", "-target", "x86-windows-gnu",
          "-O1", source, "-o", out, "-lole32", "-loleaut32", "-luuid"]


def venv_steps(local: str) -> List[List[str]]:
  """Returns the commands that give `local`/venv the pinned Zig toolchain."""
  p = helper_paths(local)
  steps = []
  if not os.path.exists(p["python"]):
    steps.append([sys.executable, "-m", "venv", p["venv"]])
  steps.append([p["python"], "-m", "pip", "install", "-q", ZIG_PACKAGE])
  return steps


def regtlb_command(wine: str, exe: str, dll: str) -> List[str]:
  """Returns the wine command that registers the type library in `dll`."""
  return [wine, exe, dll]


def build_regtlb(local: str,
                 run: Callable[..., "subprocess.CompletedProcess"] =
                 subprocess.run) -> str:
  """Builds regtlb.exe if missing or older than its source.

  Needs network access the first time (pip fetches the pinned compiler).
  Returns the path of the executable; raises RuntimeError on failure.
  """
  p = helper_paths(local)
  exe = p["regtlb"]
  if (os.path.exists(exe) and
      os.path.getmtime(exe) >= os.path.getmtime(SOURCE)):
    return exe
  os.makedirs(os.path.dirname(exe), exist_ok=True)
  steps = venv_steps(local) + [compile_command(p["python"], SOURCE, exe)]
  for cmd in steps:
    result = run(cmd, capture_output=True, text=True)
    if result.returncode != 0:
      raise RuntimeError(f"helper build failed: {' '.join(cmd[:4])}: "
                         f"{(result.stderr or '')[-400:]}")
  return exe
