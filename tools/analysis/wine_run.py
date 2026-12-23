#!/usr/bin/env python3
"""Runs a Windows exe under the repository's existing Wine environment.

Thin wrapper over tools/launch/macos.py (imported read-only) for research
helpers: it never edits the launcher. Must run outside the agent sandbox.

Usage: wine_run.py [--debug CHANNELS] [--timeout S] [--out FILE]
                   <exe> [args...]
CHANNELS is a WINEDEBUG string such as "+loaddll" (default "-all"); avoid
+relay. The wineserver is stopped afterwards with `wineserver -k`.
"""

import argparse
import os
import subprocess
import sys
from typing import List, Tuple

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../.."))
sys.path.insert(0, os.path.join(ROOT, "tools/launch"))
import macos  # noqa: E402

# Wine's own message when its desktop process did not come up in time: every
# window creation in that run then fails, whatever the program does.
NO_DESKTOP = b"The explorer process failed to start."
ATTEMPTS = 3


def run_exe(argv: List[str], debug: str = "-all",
            timeout: int = 300) -> Tuple[int, bytes, bytes]:
  """Runs `argv` (exe path first) under Wine.

  Args:
    argv: Windows executable path followed by its arguments.
    debug: WINEDEBUG value.
    timeout: Seconds before the process is abandoned.

  Returns:
    (exit code, stdout, stderr); exit code is -1 on timeout. A run whose
    desktop never started is repeated, up to ATTEMPTS times in all.
  """
  local = os.path.join(ROOT, "local")
  p = macos.paths(local)
  env = macos.wine_env(local, debug=debug + ",err+winediag")
  for _ in range(ATTEMPTS):
    try:
      r = subprocess.run([macos.wine_bin(p["runtime"]), *argv], env=env,
                         capture_output=True, timeout=timeout)
      code, out, err = r.returncode, r.stdout, r.stderr
    except subprocess.TimeoutExpired as exc:
      code, out, err = -1, exc.stdout or b"", exc.stderr or b""
    subprocess.run([macos.wine_bin(p["runtime"], "wineserver"), "-k"],
                   env=env, check=False)
    if NO_DESKTOP not in err:
      break
    print("wine_run: the Wine desktop did not start; retrying",
          file=sys.stderr)
  return code, out, err


def main() -> int:
  ap = argparse.ArgumentParser(description=__doc__)
  ap.add_argument("--debug", default="-all")
  ap.add_argument("--timeout", type=int, default=300)
  ap.add_argument("--out", help="write stdout here")
  ap.add_argument("--err", help="write stderr here (e.g. WINEDEBUG trace)")
  ap.add_argument("argv", nargs="+")
  a = ap.parse_args()
  code, out, err = run_exe(a.argv, a.debug, a.timeout)
  if a.out:
    open(a.out, "wb").write(out)
  else:
    sys.stdout.buffer.write(out)
  if a.err:
    open(a.err, "wb").write(err)
  print(f"exit={code} stdout={len(out)}B stderr={len(err)}B",
        file=sys.stderr)
  return 0 if code == 0 else 1


if __name__ == "__main__":
  sys.exit(main())
