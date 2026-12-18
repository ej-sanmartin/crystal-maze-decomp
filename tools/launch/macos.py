"""macOS (Apple Silicon) launch path: Rosetta 2 + CrossOver-derived Wine.

Everything is derived under local/ (gitignored). The original install is
never modified: it is cloned (APFS copy-on-write) into local/run/game.
Compatibility components only; no game code is changed.
"""

import hashlib
import os
import shutil
import subprocess
import tarfile
import urllib.request
from typing import Dict, List, Optional

import helpers
import manifest

# Pinned compatibility runtime (Sikarugir, CrossOver 24.0.7 / wine-9.0).
# Vanilla Wine 11 stable/devel fault in wow64cpu under Rosetta (docs).
ENGINE = (
    "https://github.com/Sikarugir-App/Engines/releases/download/v1.0/"
    "WS12WineCX24.0.7_7.tar.xz",
    "203f9e9fd6c2cc77e6525d798a434ced326145db34a356355e05659d3445fd1c",
)
TEMPLATE = (
    "https://github.com/Sikarugir-App/Template/releases/download/v1.0/"
    "Template-1.0.31.tar.xz",
    "39f8d3ee1bfbb6f106cddef7a6106159b49d4ac5427e7f138f1284e7091a81f5",
)


def paths(local: str) -> Dict[str, str]:
  """Returns the standard locations under the local/ directory."""
  return {
      "dl": os.path.join(local, "tools", "dl"),
      "runtime": os.path.join(local, "tools", "cx-runtime"),
      "prefix": os.path.join(local, "wine", "prefix-cx"),
      "stage": os.path.join(local, "run", "game"),
      "logs": os.path.join(local, "run", "logs"),
  }


def wine_bin(runtime: str, name: str = "wine") -> str:
  """Returns the path of a binary inside the runtime bundle."""
  return os.path.join(runtime, "wswine.bundle", "bin", name)


def wine_env(local: str, debug: str = "err+all") -> Dict[str, str]:
  """Builds the environment for Wine processes.

  Args:
    local: path of the local/ directory.
    debug: value for WINEDEBUG.

  Returns:
    A copy of os.environ with the Wine variables set.
  """
  p = paths(local)
  env = dict(os.environ)
  env.update({
      "DYLD_FALLBACK_LIBRARY_PATH": p["runtime"] + ":/usr/lib:/usr/local/lib",
      "WINEPREFIX": p["prefix"],
      "WINEDLLOVERRIDES": "mscoree,mshtml=",
      "MVK_CONFIG_LOG_LEVEL": "1",
      "WINEDEBUG": debug,
  })
  env.pop("WINEARCH", None)  # unsupported in WoW64 mode
  return env


def to_wine_path(path: str) -> str:
  """Converts an absolute unix path to a Wine Z: drive path."""
  return "Z:" + os.path.abspath(path).replace("/", "\\")


def registry_commands(runtime: str, stage: str) -> List[List[str]]:
  """Returns the wine commands that register the WebDriver COM class.

  The 32-bit registry view is used (/reg:32) because Maze.exe is 32-bit.
  """
  key = (f"HKCR\\CLSID\\{manifest.WEBDRIVER_CLSID}\\InprocServer32")
  dll = to_wine_path(os.path.join(stage, *manifest.WEBDRIVER_DLL.split("/")))
  wine = wine_bin(runtime)
  return [
      [wine, "reg", "add", key, "/ve", "/d", dll, "/f", "/reg:32"],
      [wine, "reg", "add", key, "/v", "ThreadingModel", "/d",
       manifest.WEBDRIVER_THREADING, "/f", "/reg:32"],
  ]


def stage_install(src: str, local: str, refresh: bool = False) -> str:
  """Clones the original install into <local>/run/game (copy-on-write).

  The destination is fixed, so a refresh can only ever delete a previous
  staged copy, never an arbitrary directory.

  Args:
    src: user-supplied install directory (left untouched).
    local: path of the local/ directory.
    refresh: replace an existing staged copy.

  Returns:
    "cloned", "copied" or "exists".
  """
  dst = paths(local)["stage"]
  if os.path.realpath(src) == os.path.realpath(dst):
    raise ValueError("source and staging directory are the same")
  if os.path.exists(dst):
    if not refresh:
      return "exists"
    shutil.rmtree(dst)
  os.makedirs(os.path.dirname(dst), exist_ok=True)
  result = subprocess.run(["cp", "-cR", src, dst], capture_output=True)
  if result.returncode == 0:
    return "cloned"
  shutil.copytree(src, dst, symlinks=True)
  return "copied"


def _download(url: str, sha256: str, dest_dir: str) -> str:
  """Downloads url into dest_dir if absent and verifies its SHA-256."""
  os.makedirs(dest_dir, exist_ok=True)
  path = os.path.join(dest_dir, url.rsplit("/", 1)[1])
  if not os.path.exists(path):
    urllib.request.urlretrieve(url, path)
  digest = hashlib.sha256()
  with open(path, "rb") as handle:
    for chunk in iter(lambda: handle.read(1 << 20), b""):
      digest.update(chunk)
  if digest.hexdigest() != sha256:
    raise RuntimeError(f"checksum mismatch for {path}")
  return path


def setup_runtime(local: str) -> str:
  """Downloads, verifies and assembles the compatibility runtime.

  Layout: <runtime>/ holds the Template's Frameworks libraries plus
  wswine.bundle. The wine loader gets an absolute rpath because Wine
  re-executes from a temp copy where @loader_path/../../ breaks.

  Returns:
    The runtime directory.
  """
  p = paths(local)
  runtime = p["runtime"]
  if os.path.exists(wine_bin(runtime)):
    return runtime
  work = os.path.join(local, "tools", "work")
  os.makedirs(work, exist_ok=True)
  for url, digest in (ENGINE, TEMPLATE):
    archive = _download(url, digest, p["dl"])
    with tarfile.open(archive) as tar:
      tar.extractall(work, filter="data")
  frameworks = None
  for name in os.listdir(work):
    candidate = os.path.join(work, name, "Contents", "Frameworks")
    if os.path.isdir(candidate):
      frameworks = candidate
  if frameworks is None or not os.path.isdir(
      os.path.join(work, "wswine.bundle")):
    raise RuntimeError("unexpected archive layout")
  os.makedirs(runtime, exist_ok=True)
  subprocess.run(["cp", "-cR", frameworks + "/.", runtime], check=True)
  subprocess.run(["cp", "-cR", os.path.join(work, "wswine.bundle"),
                  runtime], check=True)
  loader = wine_bin(runtime)
  subprocess.run(["install_name_tool", "-add_rpath", runtime, loader],
                 check=True, capture_output=True)
  subprocess.run(["codesign", "--force", "-s", "-", loader], check=True,
                 capture_output=True)
  shutil.rmtree(work)
  return runtime


def register_webdriver(local: str) -> None:
  """Registers the WebDriver COM class and its type library (32-bit view).

  The type library is required: the control raises its events through
  interfaces it describes, and without it the game never receives its
  per-frame tick (black window). Builds regtlb.exe on first use.
  """
  p = paths(local)
  env = wine_env(local)
  os.makedirs(os.path.dirname(p["prefix"]), exist_ok=True)  # Wine won't.
  dll = to_wine_path(os.path.join(p["stage"],
                                  *manifest.WEBDRIVER_DLL.split("/")))
  commands = registry_commands(p["runtime"], p["stage"])
  commands.append(helpers.regtlb_command(wine_bin(p["runtime"]),
                                         helpers.build_regtlb(local), dll))
  for cmd in commands:
    result = subprocess.run(cmd, env=env, capture_output=True, text=True)
    if result.returncode != 0:
      raise RuntimeError(f"wine command failed: {' '.join(cmd[:3])}: "
                         f"{result.stderr[-400:]}")
  # Flushes the registry to disk; a hard kill would lose the writes.
  subprocess.run([wine_bin(p["runtime"], "wineserver"), "-k"], env=env,
                 check=False)


def launch(local: str, seconds: Optional[int] = None,
           debug: str = "err+all") -> int:
  """Runs the unmodified Maze.exe from the staged copy.

  Args:
    local: path of the local/ directory.
    seconds: stop after this many seconds (smoke test); None = until exit.
    debug: WINEDEBUG channels.

  Returns:
    The process return code (124 when stopped by the time limit).
  """
  p = paths(local)
  os.makedirs(p["logs"], exist_ok=True)
  log_path = os.path.join(p["logs"], "launch.log")
  with open(log_path, "wb") as log:
    proc = subprocess.Popen([wine_bin(p["runtime"]), "Maze.exe"],
                            cwd=p["stage"], env=wine_env(local, debug),
                            stdout=log, stderr=subprocess.STDOUT)
    try:
      return proc.wait(timeout=seconds)
    except subprocess.TimeoutExpired:
      proc.terminate()
      subprocess.run([wine_bin(p["runtime"], "wineserver"), "-k"],
                     env=wine_env(local), check=False)
      return 124
