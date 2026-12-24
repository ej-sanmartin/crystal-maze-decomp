#!/usr/bin/env python3
"""Loads level 1 of the lifted game repeatedly and counts how runs end.

Each run is in the background (small window, no focus, silent) with scripted
input. Runs may be parallel; each worker has its own copy of the saved data,
so the real saves are never written.

Usage: cmr_stress.py [--runs N] [--jobs J] [--script F] [--seconds S]
                     [--host BINARY]
"""
import argparse
import concurrent.futures
import os
import queue
import shutil
import subprocess
import sys

import cmr_game as G

# Printed (with --input-log) once the level is running.
LOADED = "guest dinput keyboard acquired"


def saves_for(out, worker):
  """Returns a fresh data home for `worker`, seeded from the game's."""
  home = os.path.join(out, f"home{worker}")
  shutil.rmtree(home, ignore_errors=True)
  src = os.path.join(G.GAME, "userdata", "cmrgame")
  if os.path.isdir(src):
    shutil.copytree(src, os.path.join(home, "cmrgame"),
                    ignore=shutil.ignore_patterns("crashes", "hangs"))
  return home


def one_run(args, host, out, homes, run):
  """Runs the game once; returns (run, outcome, exit code, log path)."""
  home = homes.get()
  log = os.path.join(out, f"run_{run:03}.log")
  env = dict(os.environ, XDG_DATA_HOME=home, CMRGAME_BACKGROUND="1",
             CMRGAME_INPUT_LOG="1", CMRGAME_TEST_INPUT=args.script,
             SDL_AUDIO_DRIVER="dummy")
  cmd = [host, "--log-dir", os.path.join(out, "logs"), "--data-dir",
         os.path.join(G.GAME, "data"), G.COPY]
  try:
    with open(log, "w") as f:
      try:
        code = subprocess.run(cmd, env=env, stdout=f, stderr=f,
                              timeout=args.seconds).returncode
      except subprocess.TimeoutExpired:
        code = None
  finally:
    homes.put(home)
  with open(log, errors="replace") as f:
    started = LOADED in f.read()
  if code is None:
    end = "loaded" if started else "stalled"
  else:
    # Exit 0 is the game quitting, e.g. someone closed the test window.
    end = "quit" if code == 0 else "crash"
  return run, end, code, log


def main():
  """Returns 0 only if every run loaded the level."""
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  ap.add_argument("--runs", type=int, default=20)
  ap.add_argument("--jobs", type=int, default=1)
  ap.add_argument("--script",
                  default=os.path.join(G.HERE, "level_load.txt"))
  ap.add_argument("--seconds", type=int, default=44,
                  help="when a run that is still going is stopped")
  ap.add_argument("--host", default=os.path.join(G.R.HOST_BUILD, "maze"),
                  help="binary to test (default: the current build)")
  ap.add_argument("--out", default=os.path.join(G.GAME, "stress"),
                  help="directory for logs and the copied saves")
  args = ap.parse_args()
  host = args.host
  out = os.path.abspath(args.out)
  os.makedirs(out, exist_ok=True)
  homes = queue.Queue()
  for worker in range(args.jobs):
    homes.put(saves_for(out, worker))
  counts = {"loaded": 0, "crash": 0, "stalled": 0, "quit": 0}
  with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
    runs = [pool.submit(one_run, args, host, out, homes, n)
            for n in range(1, args.runs + 1)]
    for done in concurrent.futures.as_completed(runs):
      run, end, code, log = done.result()
      counts[end] += 1
      detail = f" (exit {code}, {log})" if code is not None else ""
      print(f"run {run}/{args.runs}: {end}{detail}", flush=True)
  print(", ".join(f"{k} {v}" for k, v in counts.items()))
  return 0 if counts["loaded"] == args.runs else 1


if __name__ == "__main__":
  sys.exit(main())
