#!/usr/bin/env python3
"""Native-only failure classification checks (not Wine records).

Runs the `interop` host app with the fail_* tokens of
experiments/recomp_interop/imp_main.c. Each must end the process with a
fatal message carrying the expected failure class (runtime/diag.h) after
the guest printed its "before" record, so a loader failure is never
confused with a dispatch failure and nothing silently succeeds.

The hang cases check the watchdog's diagnostics instead (runtime/watchdog.h):
the process never ends by itself, so it is killed once the dump is written.

Usage: failcases.py            exit 0 if every case classifies as expected
"""
import json
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cmr_recomp as rc  # noqa: E402

# token: (class in the fatal message, text that must also appear)
CASES = {
    "fail_unimpl": ("dispatch.unimplemented_import", "GetSystemPowerStatus"),
    "fail_dll": ("dispatch.unmodelled_dll", "comctl32.dll!InitCommonControls"),
    "fail_data": ("data.import_access", "ntdll.dll!NlsMbCodePageTag"),
    "fail_assert": ("guest assertion failed", "x > 0, file file.c, line 12"),
}


def run_case(token, klass, text):
  """Returns (ok, one-line summary) for one fail_* token."""
  app = rc.load_registry()["interop"]
  env = dict(os.environ, INTEROP_BACKGROUND="1")
  r = subprocess.run([os.path.join(rc.HOST_BUILD, "interop"), app["exe"],
                      os.path.dirname(app["exe"]), token], env=env,
                     capture_output=True, text=True, timeout=120)
  before = f"{token}_before" in r.stdout
  ok = r.returncode != 0 and before and klass in r.stderr and text in r.stderr
  return ok, (f"exit {r.returncode}, record before failure: {before}, "
              f"class {klass} reported: {klass in r.stderr}")


# Hang diagnostics: token: (stderr marker, texts the dump file must hold).
HANGS = {
    "fail_hang_wait": ("every guest thread is blocked in an infinite wait",
                       ["blocked in WaitForSingleObject", "recent imports",
                        "CreateThread"]),
    "fail_hang_init": ("start-up has not left its stage",
                       ["last stage: module.init guest idep_a.dll"]),
}


def run_exit():
  """msvcrt exit(5): _onexit functions newest first, no code after it, and
  the process exit code is 5. Returns (ok, summary)."""
  app = rc.load_registry()["interop"]
  env = dict(os.environ, INTEROP_BACKGROUND="1")
  r = subprocess.run([os.path.join(rc.HOST_BUILD, "interop"), app["exe"],
                      os.path.dirname(app["exe"]), "crt_exit"], env=env,
                     capture_output=True, text=True, timeout=120)
  names = [l.split()[0] for l in r.stdout.splitlines() if l.startswith("crt_")]
  want = ["crt_exit_before", "crt_exit_c", "crt_exit_b", "crt_exit_a"]
  return names == want and r.returncode == 5, (
      f"exit {r.returncode}, records {names}")


def run_hang(token, marker, texts):
  """Runs a hang case with a 1 s watchdog; returns (ok, summary)."""
  app = rc.load_registry()["interop"]
  env = dict(os.environ, INTEROP_BACKGROUND="1", INTEROP_WATCHDOG_SECS="1")
  p = subprocess.Popen([os.path.join(rc.HOST_BUILD, "interop"), app["exe"],
                        os.path.dirname(app["exe"]), token], env=env,
                       stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                       text=True)
  os.set_blocking(p.stderr.fileno(), False)
  seen, deadline = "", time.time() + 60
  while time.time() < deadline and "written to" not in seen:
    try:
      seen += p.stderr.read() or ""
    except (BlockingIOError, TypeError):
      pass
    time.sleep(0.2)
  p.kill()
  p.wait()
  m = re.search(r"written to (.+)$", seen, re.M)
  dump = open(m.group(1).strip()).read() if m else ""
  missing = [t for t in texts if t not in dump]
  return marker in seen and not missing, (
      f"marker {marker in seen}, dump lacks {missing}")


def main():
  bad = 0
  results = {}
  for token, (marker, texts) in HANGS.items():
    ok, line = run_hang(token, marker, texts)
    print(f"{'PASS' if ok else 'FAIL'} hangcase {token}: {line}")
    bad += not ok
    results[token] = ok
  ok, line = run_exit()
  print(f"{'PASS' if ok else 'FAIL'} exitcase crt_exit: {line}")
  bad += not ok
  results["crt_exit"] = ok
  for token, (klass, text) in CASES.items():
    ok, line = run_case(token, klass, text)
    print(f"{'PASS' if ok else 'FAIL'} failcase {token}: {line}")
    bad += not ok
    results[token] = ok
  out = os.path.join(rc.ROOT, "local/recomp/failcases_last.json")
  with open(out, "w") as fh:
    json.dump(results, fh)
  return 1 if bad else 0


if __name__ == "__main__":
  sys.exit(main())
