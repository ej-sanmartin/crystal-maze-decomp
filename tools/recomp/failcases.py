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
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cmr_recomp as rc  # noqa: E402

# name: (guest token, texts that must reach stderr, extra environment)
CASES = {
    "fail_unimpl": ("fail_unimpl", ["dispatch.unimplemented_import",
                                    "GetSystemPowerStatus"], {}),
    "fail_dll": ("fail_dll", ["dispatch.unmodelled_dll",
                              "comctl32.dll!InitCommonControls"], {}),
    "fail_data": ("fail_data", ["data.import_access",
                                "ntdll.dll!NlsMbCodePageTag"], {}),
    "fail_assert": ("fail_assert", ["guest assertion failed",
                                    "x > 0, file file.c, line 12"], {}),
    # A failed COM activation, then an exit before anything is presented.
    "fail_com": ("fail_com", ["no in-process server registered",
                              "ExitProcess(3, before the first presented"], {}),
    # An unresolved import between lifted DLLs warns at load and fails only
    # when it is called.
    "fail_ghost": ("fail_ghost", [
        "loader: ighost.dll imports idep_b.dll!b_ghost", "fail_ghost_loaded",
        "loader.entry_point_not_found"], {}),
    # The host graphics device cannot be created.
    "fail_gfx": ("dd1", ["SDL_CreateGPUDevice", "cannot create the graphics"],
                 {"SDL_GPU_DRIVER": "none"}),
}


def command(token):
  """The command line that runs the interop host with a guest token."""
  app = rc.load_registry()["interop"]
  return [os.path.join(rc.HOST_BUILD, "interop"), app["exe"],
          os.path.dirname(app["exe"]), token]


def run_case(token, texts, extra):
  """Returns (ok, one-line summary) for one failing run."""
  env = dict(os.environ, INTEROP_BACKGROUND="1", **extra)
  r = subprocess.run(command(token), env=env, capture_output=True, text=True,
                     timeout=120)
  before = not token.startswith("fail_") or f"{token}_before" in r.stdout
  both = r.stderr + r.stdout
  missing = [t for t in texts if t not in both]
  # A second fault while reporting would replace the failure being reported.
  clean = "(runtime bug)" not in both
  return r.returncode != 0 and before and clean and not missing, (
      f"exit {r.returncode}, record before failure: {before}, "
      f"report itself faulted: {not clean}, report lacks {missing}")


# Hang diagnostics: token: (stderr marker, texts the dump file must hold).
HANGS = {
    "fail_hang_wait": ("every guest thread is blocked in an infinite wait",
                       ["blocked in WaitForSingleObject", "recent imports",
                        "CreateThread"]),
    "fail_hang_init": ("start-up has not left its stage",
                       ["last stage: module.init guest idep_a.dll",
                        "guest modules:", "reproduce: "]),
    "fail_hang_pump": ("window messages stopped before the first frame",
                       ["window.created", "(interop.exe)"]),
    "fail_hang_event": ("no frame and no window message pumped since start-up",
                        ["blocked in WaitForSingleObject", "guest.entry"]),
    "fail_hang_typelib": ("no frame and no window message pumped",
                          ["#162 from guest", "-> 8002801D"]),
}


def run_exit():
  """msvcrt exit(5): _onexit functions newest first, no code after it, and
  the process exit code is 5. Returns (ok, summary)."""
  app = rc.load_registry()["interop"]
  env = dict(os.environ, INTEROP_BACKGROUND="1")
  # Writes into the game folder land in the host's per-app overlay.
  unclosed = os.path.expanduser(
      "~/Library/Application Support/interop/install/crt_exit.txt")
  if os.path.exists(unclosed):
    os.remove(unclosed)
  r = subprocess.run([os.path.join(rc.HOST_BUILD, "interop"), app["exe"],
                      os.path.dirname(app["exe"]), "crt_exit"], env=env,
                     capture_output=True, text=True, timeout=120)
  names = [l.split()[0] for l in r.stdout.splitlines() if l.startswith("crt_")]
  want = ["crt_exit_before", "crt_exit_c", "crt_exit_b", "crt_exit_a"]
  kept = ""
  if os.path.exists(unclosed):
    with open(unclosed) as fh:
      kept = fh.read()
  return names == want and r.returncode == 5 and kept == "kept", (
      f"exit {r.returncode}, records {names}, unclosed file {kept!r}")


def run_host_input():
  """Scripted host clicks and keys reach the child window under the cursor
  and the focus window, in its client coordinates. The host window is then
  twice as wide as the 200 x 150 frame, so it is pillarboxed: a click on a
  black bar is dropped. Returns (ok, summary)."""
  app = rc.load_registry()["interop"]
  with tempfile.NamedTemporaryFile("w", suffix=".txt") as script:
    script.write("0.5 hostsize 400 150\n1.5 pointer 50 40\n2 click\n"
                 "3 pointer 150 40\n4 click\n5 key P\n")
    script.flush()
    env = dict(os.environ, INTEROP_BACKGROUND="1",
               INTEROP_TEST_INPUT=script.name)
    r = subprocess.run(
        [os.path.join(rc.HOST_BUILD, "interop"), app["exe"],
         os.path.dirname(app["exe"]), "hostinput"],
        env=env, capture_output=True, text=True, timeout=120)
  # A record reads "<name> i <input> => <value>".
  got = [[w[0], w[-1]] for w in map(str.split, r.stdout.splitlines())
         if w and w[0].startswith("host_")]
  # The child is at (20, 10), so client (50, 40) is (30, 30) in it.
  want = [["host_down_window", "2"], ["host_down_at", "001e001e"],
          ["host_key_window", "2"], ["host_done", "1"]]
  return r.returncode == 0 and got == want, f"exit {r.returncode}, got {got}"


def run_shell_exec():
  """ShellExecuteExA opens only a document in the allowed folder; web
  addresses, programs and escaping paths are refused with "Not Available"
  (answered automatically here). Returns (ok, summary)."""
  app = rc.load_registry()["interop"]
  home = os.path.dirname(app["exe"])
  os.makedirs(os.path.join(home, "docs"), exist_ok=True)
  for name in ("docs/page.htm", "page.htm"):
    with open(os.path.join(home, name), "w") as fh:
      fh.write("<p>fixture</p>\n")
  r = subprocess.run(
      [os.path.join(rc.HOST_BUILD, "interop"), app["exe"], home, "shellexec"],
      env=dict(os.environ, INTEROP_BACKGROUND="1"), capture_output=True,
      text=True, timeout=120)
  got = {}
  for w in map(str.split, r.stdout.splitlines()):
    if w and w[0].startswith("exec_"):
      got.setdefault(w[0], []).append(int(w[-1], 16))
  opens = [1, 0, 1, 0, 0, 0, 0, 1]
  want = {"exec_ok": opens, "exec_instance_ok": opens,
          "exec_no_process": [1] * 8, "exec_error": [5] * 5}
  opened = r.stderr.count("(background run, not opened)")
  refused = r.stderr.count('MessageBox: Not Available')
  ok = r.returncode == 0 and got == want and (opened, refused) == (3, 5)
  return ok, f"exit {r.returncode}, opened {opened}, refused {refused}, {got}"


def run_turn():
  """With one_guest_thread no two guest threads run at once (without it
  they do, which shows the fixture can tell) and a thread polling memory
  still sees another one's write. Returns (ok, summary)."""
  app = rc.load_registry()["interop"]
  got = []
  for extra in (["turn", "oneguest"], ["turn"]):
    r = subprocess.run(
        [os.path.join(rc.HOST_BUILD, "interop"), app["exe"],
         os.path.dirname(app["exe"]), *extra],
        env=dict(os.environ, INTEROP_BACKGROUND="1"), capture_output=True,
        text=True, timeout=120)
    got.append({w[0]: int(w[-1], 16)
                for w in map(str.split, r.stdout.splitlines())
                if w and w[0].startswith("turn_")})
  ok = (got[0] == {"turn_overlapped": 0, "turn_polled": 1} and
        got[1] == {"turn_overlapped": 1, "turn_polled": 1})
  return ok, f"one at a time {got[0]}, parallel {got[1]}"


def run_hang(token, marker, texts):
  """Runs a hang case with 1 s and 3 s watchdog limits; returns (ok,
  summary)."""
  env = dict(os.environ, INTEROP_BACKGROUND="1", INTEROP_WATCHDOG_SECS="1",
             INTEROP_STARTUP_SECS="3")
  p = subprocess.Popen(command(token), env=env, stdout=subprocess.DEVNULL,
                       stderr=subprocess.PIPE, text=True)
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
  ok, line = run_host_input()
  print(f"{'PASS' if ok else 'FAIL'} inputcase hostinput: {line}")
  bad += not ok
  results["hostinput"] = ok
  ok, line = run_shell_exec()
  print(f"{'PASS' if ok else 'FAIL'} shellcase shellexec: {line}")
  bad += not ok
  results["shellexec"] = ok
  ok, line = run_turn()
  print(f"{'PASS' if ok else 'FAIL'} turncase guestturn: {line}")
  bad += not ok
  results["guestturn"] = ok
  for token, (guest, texts, extra) in CASES.items():
    ok, line = run_case(guest, texts, extra)
    print(f"{'PASS' if ok else 'FAIL'} failcase {token}: {line}")
    bad += not ok
    results[token] = ok
  out = os.path.join(rc.ROOT, "local/recomp/failcases_last.json")
  with open(out, "w") as fh:
    json.dump(results, fh)
  return 1 if bad else 0


if __name__ == "__main__":
  sys.exit(main())
