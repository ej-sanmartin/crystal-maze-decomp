#!/usr/bin/env python3
"""Differential comparison of a reference run against a candidate run.

Both runs print lines "<name> <i|f> <input hex> => <result>" (the fixture
harnesses in experiments/lift_fixtures and experiments/recomp_fixtures).
The reference is the unmodified x86 PE under Wine/Rosetta; the candidate is
a native build (x86recomp, or any other translator that prints the same
lines). Every reference record gets one status:

  exact          identical result text
  close          within an annotated tolerance (x87 transcendental ulps)
  known          differs, and an annotation explains it (known gap, or a
                 reference that is itself wrong); never silent
  silent-wrong   differs with no annotation: the dangerous class
  missing        the candidate never produced the record (crash/hang)

Annotations (tools/recomp/known_divergences.json; an optional `expect` pins
the architecturally defined value) are the only way to
excuse a difference. Nothing is ever replaced by a no-op.

Usage: difftest.py --reference R --candidate C [--label L] [--exit-code N]
         [--stderr F] [--annotations F] [--baseline LABEL=json ...]
         [--json OUT] [--md OUT]
Exit status 0 only if there are no silent-wrong, missing or extra records.
"""
import argparse
import collections
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
LINE = re.compile(r"^(\S+) ([if]) ([0-9a-fA-F]+) => (.*)$")

# FATAL text of the x86recomp runtime -> failure class (Phase 4 taxonomy).
FAILURE_CLASSES = [
    (r"unimplemented instruction", "unsupported instruction"),
    (r"outside lifted code|no-return call", "control-flow recovery"),
    (r"divide error|access violation|breakpoint|unhandled|exception",
     "exception handling"),
    (r"lifted DLL|cannot open|PE|relocation", "PE loading"),
    (r"unimplemented import|not implemented|HLE|stub", "Win32 API coverage"),
    (r"D3D|DirectDraw|shader|SDL_GPU", "graphics compatibility"),
    (r"DirectSound|XAudio|audio", "audio compatibility"),
    (r"address|arena|fault at", "address translation"),
]


def parse_records(text):
  """Returns [(name, kind, input, result, occurrence)] from run output."""
  seen = collections.Counter()
  rows = []
  for line in text.splitlines():
    m = LINE.match(line.rstrip())
    if not m:
      continue
    key = (m.group(1), m.group(3))
    rows.append((m.group(1), m.group(2), m.group(3), m.group(4), seen[key]))
    seen[key] += 1
  return rows


def classify_failure(stderr):
  """Maps a candidate's stderr to a failure class, or None if clean."""
  fatal = [ln for ln in stderr.splitlines() if "FATAL" in ln or "terminating" in ln]
  if not fatal:
    return None
  for pat, cls in FAILURE_CLASSES:
    if re.search(pat, fatal[0], re.I):
      return cls, fatal[0].strip()
  return "unclassified", fatal[0].strip()


def x87_close(ref, cand, tol):
  """True if two x87 results ('<20 hex> <4 hex>') differ only by tolerance.

  tol: {"max_ulp": N, "ignore_sw": mask}. The significand may differ by N
  units in the 64th bit; the status word only outside the masked bits.
  """
  a, b = ref.split(), cand.split()
  if len(a) != 2 or len(b) != 2 or len(a[0]) != 20 or len(b[0]) != 20:
    return False
  ra, rb = int(a[0], 16), int(b[0], 16)
  if (ra >> 64) != (rb >> 64):  # sign/exponent must agree
    return False
  mask = int(tol.get("ignore_sw", "0"), 16)
  if (int(a[1], 16) ^ int(b[1], 16)) & ~mask & 0xFFFF:
    return False
  return abs((ra & (2**64 - 1)) - (rb & (2**64 - 1))) <= tol.get("max_ulp", 0)


def find_annotation(name, inp, notes):
  """First annotation whose `match` (kernel) and optional `input` fit."""
  for n in notes:
    if re.fullmatch(n["match"], name) and re.fullmatch(n.get("input", ".*"), inp):
      return n
  return None


def compare(ref, cand, notes):
  """Returns (records, extra): one dict per reference record."""
  cmap = {(r[0], r[2], r[4]): r for r in cand}
  out = []
  for r in ref:
    c = cmap.pop((r[0], r[2], r[4]), None)
    rec = {"name": r[0], "input": r[2], "ref": r[3], "cand": c[3] if c else None}
    note = find_annotation(r[0], r[2], notes)
    if c is None:
      rec["status"] = "missing"
    elif c[3] == r[3]:
      rec["status"] = "exact"
    elif note and "tolerance" in note and x87_close(r[3], c[3], note["tolerance"]):
      rec["status"] = "close"
      rec["note"] = note
    elif note and "tolerance" not in note:
      # `expect`: the architecturally defined value (SDM), for kernels whose
      # reference is unreliable. The candidate must produce exactly it.
      known = "expect" not in note or c[3] == note["expect"]
      rec["status"] = "known" if known else "silent-wrong"
      rec["note"] = note
    else:
      rec["status"] = "silent-wrong"
    out.append(rec)
  return out, [k for k in cmap]


def summarize(recs):
  """Per-group (name prefix) counters plus an overall one."""
  groups = collections.OrderedDict()
  for r in recs:
    g = groups.setdefault(r["name"].split("_")[0], collections.Counter())
    g[r["status"]] += 1
    g["n"] += 1
  total = collections.Counter()
  for g in groups.values():
    total.update(g)
  return groups, total


def fixture_verdicts(recs):
  """exact if every record of a kernel name is exact, else its worst."""
  order = ["exact", "close", "known", "silent-wrong", "missing"]
  worst = {}
  for r in recs:
    cur = worst.get(r["name"], "exact")
    worst[r["name"]] = max(cur, r["status"], key=order.index)
  return worst


def render_md(report):
  t = report["total"]
  L = [f"# Differential test: {report['label']}", "",
       f"records {t['n']}: exact {t.get('exact', 0)}, close {t.get('close', 0)}, "
       f"known {t.get('known', 0)}, silent-wrong {t.get('silent-wrong', 0)}, "
       f"missing {t.get('missing', 0)}, extra {len(report['extra'])}", ""]
  if report["failure"]:
    L += [f"Execution failure: **{report['failure']['class']}** "
          f"(`{report['failure']['line']}`), exit code {report['exit_code']}", ""]
  L += ["| group | n | exact | close | known | silent-wrong | missing |",
        "|---|---|---|---|---|---|---|"]
  for g, c in report["groups"].items():
    L.append(f"| {g} | {c['n']} | {c.get('exact', 0)} | {c.get('close', 0)} | "
             f"{c.get('known', 0)} | {c.get('silent-wrong', 0)} | "
             f"{c.get('missing', 0)} |")
  bad = [r for r in report["records"] if r["status"] not in ("exact",)]
  if bad:
    L += ["", "## Non-exact records", "",
          "| kernel | input | reference | candidate | status | why |",
          "|---|---|---|---|---|---|"]
    for r in bad:
      why = r.get("note", {}).get("reason", "")
      L.append(f"| {r['name']} | {r['input']} | `{r['ref']}` | "
               f"`{r['cand']}` | {r['status']} | {why} |")
  if report["baselines"]:
    labels = list(report["baselines"])
    L += ["", "## Baselines (per fixture, arm64)", "",
          "| fixture | " + " | ".join(labels) + " | " + report["label"] + " |",
          "|---|" + "---|" * (len(labels) + 1)]
    for fx, v in report["fixtures"].items():
      cells = [report["baselines"][b].get(fx + "/arm64", {}).get("verdict", "-")
               for b in labels]
      L.append(f"| {fx} | " + " | ".join(cells) + f" | {v} |")
  return "\n".join(L) + "\n"


def build_report(ref_text, cand_text, label, notes, exit_code=0, stderr="",
                 baselines=None):
  recs, extra = compare(parse_records(ref_text), parse_records(cand_text), notes)
  groups, total = summarize(recs)
  fail = classify_failure(stderr)
  return {
      "label": label, "exit_code": exit_code, "records": recs,
      "extra": [list(k) for k in extra], "groups": groups, "total": total,
      "fixtures": fixture_verdicts(recs), "baselines": baselines or {},
      "failure": {"class": fail[0], "line": fail[1]} if fail else None,
  }


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  ap.add_argument("--reference", required=True)
  ap.add_argument("--candidate", required=True)
  ap.add_argument("--label", default="candidate")
  ap.add_argument("--exit-code", type=int, default=0)
  ap.add_argument("--stderr")
  ap.add_argument("--annotations",
                  default=os.path.join(HERE, "known_divergences.json"))
  ap.add_argument("--baseline", action="append", default=[])
  ap.add_argument("--json")
  ap.add_argument("--md")
  a = ap.parse_args()
  notes = json.load(open(a.annotations))["notes"] if os.path.exists(a.annotations) else []
  base = {}
  for b in a.baseline:
    k, p = b.split("=", 1)
    base[k] = json.load(open(p))
  err = open(a.stderr, errors="replace").read() if a.stderr else ""
  rep = build_report(open(a.reference, errors="replace").read(),
                     open(a.candidate, errors="replace").read(), a.label, notes,
                     a.exit_code, err, base)
  if a.json:
    json.dump(rep, open(a.json, "w"), indent=1, default=dict)
  md = render_md(rep)
  if a.md:
    open(a.md, "w").write(md)
  print(md.split("\n\n")[1])
  t = rep["total"]
  bad = t.get("silent-wrong", 0) + t.get("missing", 0) + len(rep["extra"])
  sys.exit(1 if bad or a.exit_code else 0)


if __name__ == "__main__":
  main()
