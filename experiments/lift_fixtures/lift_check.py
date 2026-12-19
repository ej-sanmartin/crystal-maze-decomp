#!/usr/bin/env python3
"""Scores lifted C against the Wine (x87) ground truth, per fixture kernel.

For each fixture module N in 1..6 and each target architecture this builds
harness.c + lift_shim.c (which includes the lifted C), runs it and compares
every output line with local/lift/out/wine_x86.txt.

Per-kernel status: exact | close (float, <= --max-ulp) | WRONG | CRASH |
COMPILE-FAIL. Results go to stdout and, as JSON, to --json.

Usage: lift_check.py <lifted-dir> [--tool retdec|ghidra] [--support] [--arch arm64,x86_64]
                     [--max-ulp 4] [--json FILE]
<lifted-dir> contains fix1.c .. fix6.c (e.g. local/lift/retdec).
--support adds lift_support.h (software fs:[0] only).
"""
import argparse
import collections
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
sys.path.insert(0, HERE)
import compare  # noqa: E402

LIFT = os.path.join(ROOT, "local/lift")
KERNELS = {  # fixture module -> kernels it provides
    1: ["f1_table_sum", "f1_ptr_chain"],
    2: ["f2_dot3", "f2_len3f", "f2_trig", "f2_poly", "f2_round_trunc"],
    3: ["f3_cdecl", "f3_stdcall", "f3_fastcall", "f3_ret64", "f3_retfloat"],
    4: ["f4_run"], 5: ["f5_guarded"],
    6: ["f6_madd", "f6_adds", "f6_pack"],
}


def rename_headers(lifted_src, kernels, out_dir):
  """Writes lift_rename.h/lift_unrename.h mapping lifted names to L_<name>.

  Lifters mangle names ('@' -> '_40_'); the kernel name is recovered by
  matching the unmangled prefix. Returns the number of kernels found.
  """
  text = open(lifted_src, errors="replace").read()
  defs = set(re.findall(r"^[\w\s\*]+?\b(\w+)\s*\([^;{]*\)\s*\{", text, re.M))
  pairs = []
  for k in kernels:
    for d in defs:
      core = re.sub(r"^_40_", "", d)
      core = re.sub(r"_40_\d+$", "", core)
      if core == k:
        pairs.append((d, "L_" + k))
  with open(os.path.join(out_dir, "lift_rename.h"), "w") as f:
    f.writelines(f"#define {a} {b}\n" for a, b in pairs)
  with open(os.path.join(out_dir, "lift_unrename.h"), "w") as f:
    f.writelines(f"#undef {a}\n" for a, _ in pairs)
  return len(pairs)


def first_errors(stderr, count=2):
  """First `count` compiler `error:` messages, without file paths.

  Args:
    stderr: Raw compiler stderr (bytes).
    count: Number of messages to keep.

  Returns:
    UTF-8 bytes with the messages joined by "; ".
  """
  msgs = [line.split("error:", 1)[1].strip()
          for line in stderr.decode(errors="replace").splitlines()
          if "error:" in line]
  return "; ".join(msgs[:count]).encode()[:300] or stderr[-200:]


def build_and_run(n, lifted_dir, arch, support, work, tool):
  src = os.path.join(lifted_dir, f"fix{n}.c")
  exe = os.path.join(work, f"lift{n}_{arch}")
  if not os.path.exists(src):
    return "COMPILE-FAIL", b"missing lifted source"
  rename_headers(src, KERNELS[n], work)
  cmd = ["clang", "-arch", arch, "-O1", "-ffp-contract=off", "-w",
         "-DFIX_HOST", f"-DFIX_ONLY={n}", f"-DLIFT_SHIM={n}",
         f'-DLIFTED="{src}"', f"-I{work}", f"-I{HERE}", "-fno-builtin-cos",
         os.path.join(HERE, "harness.c"), os.path.join(HERE, "lift_shim.c"),
         "-o", exe, "-lm"]
  if support:
    cmd.append("-DLIFT_SUPPORT")
  if tool == "ghidra":
    # Decompiler types are unreliable (e.g. a pointer passed to an
    # `undefined4`); accept them so the result is judged on behavior.
    cmd += ["-DLIFT_GHIDRA", "-Wno-error=int-conversion",
            "-Wno-int-conversion", "-Wno-incompatible-pointer-types"]
  r = subprocess.run(cmd, capture_output=True)
  if r.returncode:
    return "COMPILE-FAIL", first_errors(r.stderr)
  r = subprocess.run([exe], capture_output=True, timeout=60)
  return ("ok" if r.returncode == 0 else f"CRASH({r.returncode})"), r.stdout


def score(ref_rows, out, max_ulp):
  """Per-kernel verdicts for one module."""
  tmp = out.decode(errors="replace").splitlines()
  cand = []
  for line in tmp:
    p = line.split()
    if len(p) == 5 and p[3] == "=>":
      cand.append((p[0], p[1], p[2], p[4]))
  by_k = collections.OrderedDict()
  for i, r in enumerate(ref_rows):
    s = by_k.setdefault(r[0], {"n": 0, "exact": 0, "close": 0})
    s["n"] += 1
    if i < len(cand) and cand[i][:3] == r[:3]:
      if cand[i][3] == r[3]:
        s["exact"] += 1
      elif r[1] == "f" and compare.ulp(r[3], cand[i][3]) <= max_ulp:
        s["close"] += 1
  return by_k


def verdict(s, run_status):
  if run_status.startswith("CRASH") and s["exact"] + s["close"] < s["n"]:
    return run_status
  if s["exact"] == s["n"]:
    return "exact"
  if s["exact"] + s["close"] == s["n"]:
    return "close"
  return "WRONG"


def main():
  ap = argparse.ArgumentParser()
  ap.add_argument("lifted_dir")
  ap.add_argument("--support", action="store_true")
  ap.add_argument("--tool", choices=["retdec", "ghidra"], default="retdec")
  ap.add_argument("--arch", default="arm64,x86_64")
  ap.add_argument("--max-ulp", type=int, default=4)
  ap.add_argument("--json")
  a = ap.parse_args()
  a.lifted_dir = os.path.abspath(a.lifted_dir)
  ref = compare.parse(os.path.join(LIFT, "out/wine_x86.txt"))
  work = os.path.join(LIFT, "check_" + os.path.basename(
      os.path.normpath(a.lifted_dir)) + ("_support" if a.support else ""))
  os.makedirs(work, exist_ok=True)
  results = {}
  for arch in a.arch.split(","):
    for n, kernels in KERNELS.items():
      status, out = build_and_run(n, a.lifted_dir, arch, a.support, work,
                                  a.tool)
      rows = [r for r in ref if r[0] in kernels]
      if status == "COMPILE-FAIL":
        for k in kernels:
          results[f"{k}/{arch}"] = {"verdict": "COMPILE-FAIL",
                                    "note": out.decode(errors="replace")[:160]}
        continue
      for k, s in score(rows, out, a.max_ulp).items():
        results[f"{k}/{arch}"] = dict(s, verdict=verdict(s, status))
  print(f"{'kernel':16} {'arch':7} {'verdict':14} exact/close/n")
  for key, v in results.items():
    k, arch = key.split("/")
    cnt = (f"{v['exact']}/{v['close']}/{v['n']}" if "n" in v
           else v.get("note", "").replace("\n", " ")[:70])
    print(f"{k:16} {arch:7} {v['verdict']:14} {cnt}")
  if a.json:
    json.dump(results, open(a.json, "w"), indent=1)


if __name__ == "__main__":
  sys.exit(main())
