#!/usr/bin/env python3
"""Native-only failure classification checks (not Wine records).

Runs the `interop` host app with the fail_* tokens of
experiments/recomp_interop/imp_main.c. Each must end the process with a
fatal message carrying the expected failure class (runtime/diag.h) after
the guest printed its "before" record, so a loader failure is never
confused with a dispatch failure and nothing silently succeeds.

Usage: failcases.py            exit 0 if every case classifies as expected
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cmr_recomp as rc  # noqa: E402

# token: (class in the fatal message, text that must also appear)
CASES = {
    "fail_unimpl": ("dispatch.unimplemented_import", "GetSystemPowerStatus"),
    "fail_dll": ("dispatch.unmodelled_dll", "comctl32.dll!InitCommonControls"),
    "fail_data": ("data.import_access", "ntdll.dll!NlsMbCodePageTag"),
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


def main():
  bad = 0
  for token, (klass, text) in CASES.items():
    ok, line = run_case(token, klass, text)
    print(f"{'PASS' if ok else 'FAIL'} failcase {token}: {line}")
    bad += not ok
  return 1 if bad else 0


if __name__ == "__main__":
  sys.exit(main())
