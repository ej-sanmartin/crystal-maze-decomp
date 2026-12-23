"""Smoke tests of the built CMRNative.app (`cmr_native.py test`).

Each check runs the real executable (headless where it can) and looks at its
output, exit code, log files and crash reports. The records check diffs the
app's output against the Wine reference of the same guest, so it is a
differential result, not only "it did not crash".
"""
import glob
import json
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
REFERENCE = os.path.join(ROOT, "tests/references/synth.txt")
# Wine's records of the interop guest (regress.py); the integrated app runs
# the com_* and integ_* subset of them.
INTEG_REFERENCE = os.path.join(ROOT, "tests/references/interop.txt")


def run(exe, args, logs, env=None, timeout=120):
  # A test run must not be audible; the demo plays a looping chord.
  e = dict(os.environ, SDL_AUDIO_DRIVER="dummy", **(env or {}))
  return subprocess.run([exe, "--log-dir", logs] + args, capture_output=True,
                        text=True, timeout=timeout, env=e)


def last_run(logs):
  return json.load(open(os.path.join(logs, "last-run.json")))


def run_smoke(exe, config):
  if not os.path.exists(exe):
    print("not built:", exe)
    return 1
  results = []

  def check(name, ok, detail=""):
    results.append(ok)
    print(f"{'PASS' if ok else 'FAIL'} {name}{': ' + detail if detail and not ok else ''}")

  with tempfile.TemporaryDirectory() as logs:
    r = run(exe, ["--version"], logs)
    check("native arm64 process", "native arm64" in r.stdout, r.stdout)

    # Records: the three suites against the Wine reference (differential).
    r = run(exe, ["--raw", "--group", "all"], logs, env={"CMRNATIVE_BACKGROUND": "1"})
    cand = os.path.join(logs, "all.txt")
    open(cand, "w").write(r.stdout)
    open(os.path.join(logs, "all.err"), "w").write(r.stderr)
    if os.path.exists(REFERENCE):
      d = subprocess.run([sys.executable, os.path.join(ROOT, "tools/recomp/difftest.py"),
                          "--reference", REFERENCE, "--candidate", cand, "--stderr",
                          os.path.join(logs, "all.err"), "--exit-code", str(r.returncode),
                          "--label", "native-app"], capture_output=True, text=True)
      line = next((l for l in d.stdout.splitlines() if l.startswith("records")), d.stdout[-200:])
      check("records match the Wine reference", d.returncode == 0, line)
      print("     ", line)
    else:
      check("records match the Wine reference", False, "no tests/references/synth.txt")

    # The integrated app (a second guest in the bundle): DLL chain, COM
    # activation, type library, DirectDraw 1, DirectInput, DirectSound,
    # render thread and shutdown, against Wine's records of the same code.
    r = run(exe, ["--raw", "--group", "integrated"], logs,
            env={"CMRNATIVE_BACKGROUND": "1"})
    cand = os.path.join(logs, "integ.txt")
    open(cand, "w").write(r.stdout)
    open(os.path.join(logs, "integ.err"), "w").write(r.stderr)
    check("integrated app exits cleanly", r.returncode == 0 and
          "integ_shutdown i" in r.stdout, f"rc={r.returncode} {r.stderr[-200:]}")
    if os.path.exists(INTEG_REFERENCE):
      ref = os.path.join(logs, "integ_ref.txt")
      with open(ref, "w") as f:
        f.writelines(l for l in open(INTEG_REFERENCE)
                     if l.startswith(("com_", "integ_")))
      d = subprocess.run([sys.executable, os.path.join(ROOT, "tools/recomp/difftest.py"),
                          "--reference", ref, "--candidate", cand, "--stderr",
                          os.path.join(logs, "integ.err"), "--exit-code",
                          str(r.returncode), "--label", "native-integ"],
                         capture_output=True, text=True)
      line = next((l for l in d.stdout.splitlines() if l.startswith("records")), d.stdout[-200:])
      check("integrated app records match the Wine reference", d.returncode == 0, line)
      print("     ", line)
    else:
      check("integrated app records match the Wine reference", False,
            "no tests/references/interop.txt")

    # Preflight: imports bound, report written, nothing executed.
    r = run(exe, ["--raw", "--preflight"], logs)
    check("preflight report", r.returncode == 0 and "imports without a handler" in r.stdout
          and last_run(logs)["state"] == "preflight", r.stderr[-200:])

    # A deliberate missing API: fatal, named, persisted, crash report written.
    r = run(exe, ["--group", "unimplemented"], logs, env={"CMRNATIVE_BACKGROUND": "1"})
    st = last_run(logs)
    check("unimplemented API is fatal and named",
          r.returncode == 3 and st["state"] == "fatal" and "GetSystemPowerStatus" in st["why"],
          f"rc={r.returncode} {st['state']} {st['why']}")
    check("last completed stage is recorded", st["last_stage"] == "guest.entry", st["last_stage"])
    check("crash report written", len(glob.glob(os.path.join(logs, "crashes", "crash-*.txt"))) >= 1)
    fr = st.get("failure") or {}
    check("failure record is classified with its context",
          fr.get("class") == "dispatch.unimplemented_import" and
          fr.get("function") == "GetSystemPowerStatus" and fr.get("module") == "synth.exe" and
          fr.get("last_ok") and "--group unimplemented" in st.get("repro", ""), str(fr))
    crash = sorted(glob.glob(os.path.join(logs, "crashes", "crash-*.txt")))[-1]
    check("crash report carries the failure record",
          "failure record:" in open(crash).read())

    r = run(exe, ["--group", "unhandled"], logs, env={"CMRNATIVE_BACKGROUND": "1"})
    st = last_run(logs)
    check("unhandled guest exception is reported", r.returncode != 0 and st["state"] in
          ("fatal", "crashed"), f"rc={r.returncode} {st['state']} {st['why']}")

    r = run(exe, ["--group", "cxxfatal"], logs, env={"CMRNATIVE_BACKGROUND": "1"})
    st = last_run(logs)
    check("uncaught C++ exception is fatal and names its type",
          r.returncode != 0 and st["state"] == "fatal" and
          "unhandled C++ exception of type" in st["why"],
          f"rc={r.returncode} {st['state']} {st['why']}")

    r = run(exe, ["--self-test", "abort"], logs)
    st = last_run(logs)
    check("abort produces a crash report", st["state"] == "crashed" and r.returncode != 0,
          f"{st['state']} rc={r.returncode}")

    # The interactive demo, headless, with frame capture: pixels must vary.
    shots = os.path.join(logs, "shots")
    os.makedirs(shots)
    r = run(exe, ["--group", "demo", "--frames", "60"], logs,
            env={"CMRNATIVE_BACKGROUND": "1", "CMRNATIVE_SHOT_EVERY": "30",
                 "CMRNATIVE_SHOT_DIR": shots})
    st = last_run(logs)
    check("demo exits cleanly after 60 frames", r.returncode == 0 and st["frames"] >= 59,
          f"rc={r.returncode} frames={st['frames']}")
    bmps = sorted(glob.glob(os.path.join(shots, "*.bmp")))
    check("demo rendered frames differ", len(bmps) >= 2 and
          open(bmps[0], "rb").read() != open(bmps[-1], "rb").read())
    if bmps:
      data = open(bmps[-1], "rb").read()[54:]
      check("demo frame is not a flat colour", len(set(data[i:i + 4] for i in
                                                       range(0, len(data), 400))) > 8)
    logs_n = glob.glob(os.path.join(logs, "cmr-native-*.log"))
    check("every launch left a log", len(logs_n) >= 7 and
          os.path.islink(os.path.join(logs, "latest.log")), str(len(logs_n)))
    last_log = open(os.path.realpath(os.path.join(logs, "latest.log"))).read()
    check("log carries stages and the report state", "stage runtime.entry" in last_log
          and re.search(r"finish: exited", last_log) is not None)

  print(f"smoke ({config}): {sum(results)}/{len(results)} passed")
  if config == "Release":  # the record regress.py's patch check reads
    out = os.path.join(ROOT, "local/native/smoke_last.json")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    json.dump({"passed": sum(results), "total": len(results)}, open(out, "w"))
  return 0 if all(results) else 1
