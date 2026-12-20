#!/usr/bin/env python3
"""Compatibility report for the x86recomp research: three separate axes.

  translation   differential results of the lifted fixtures vs the reference
                (exact / close / known / silent-wrong / missing), per suite
  runtime API   what the HLE runtime models (implemented / partial / stub /
                declared-only), and which game imports a fixture verifies
  application   the game census: lifter coverage per module, import status
                over the game's dependency set, prioritised gaps (P0-P4)

There is deliberately no combined score or completion percentage: the axes
measure different things (a stub is never counted as support). The report
also lists known behavioural discrepancies, Windows validation status and
the changes since the previous baseline.

Usage: compat_report.py [--refresh] [--baseline FILE] [--save-baseline]
  --refresh        re-run census.py / census_priority.py first
  --baseline FILE  previous report.json to diff against
                   (default local/compat/baseline.json)
  --save-baseline  afterwards store this report as the new baseline
Writes local/compat/report.json and report.md (gitignored).
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
sys.path.insert(0, HERE)
import regress  # noqa: E402

OUT = os.path.join(ROOT, "local/compat")
STATES = ("exact", "close", "known", "silent-wrong", "missing")


def load(path):
  """Parsed JSON file, or None if it does not exist."""
  path = path if os.path.isabs(path) else os.path.join(ROOT, path)
  if not os.path.exists(path):
    return None
  with open(path) as f:
    return json.load(f)


def translation():
  """Per-suite differential results and the known discrepancies."""
  out = {"suites": {}, "discrepancies": []}
  for name in regress.SUITES:
    d = load(f"local/recomp/{name}/diff.json")
    if d is None:
      out["suites"][name] = {"error": "no diff.json (run regress.py)"}
      continue
    t = d["total"]
    out["suites"][name] = {"records": t["n"], "extra": len(d["extra"]),
                           **{k: t.get(k, 0) for k in STATES},
                           "failure": d.get("failure")}
    for r in d["records"]:
      if r["status"] in ("known", "close"):
        out["discrepancies"].append({
            "suite": name, "kernel": r["name"], "status": r["status"],
            "category": (r.get("note") or {}).get("category", "?")})
  w = load("local/windows/compare.json")
  host = (w or {}).get("host", {})
  out["windows"] = ("not run" if w is None else
                    "valid reference" if host.get("valid_reference") else
                    "results present but host is not genuine Windows x86-64")
  return out


def runtime_api(census):
  """HLE runtime coverage, and the game's imports a fixture verifies."""
  hle = census["hle"]
  verified = {(i["dll"], i["name"]) for i in census["imports"]
              if i.get("verified_by_fixture")}
  return {"hle_entries": hle["by_status"], "hle_dlls": len(hle["dlls"]),
          "game_imports_verified_by_fixture": len(verified)}


def application(census, prio):
  """Lifter coverage, import status and gaps for the game census."""
  mods = {m: {"functions": v["lift"]["functions"],
              "instructions": v["lift"]["instructions"],
              "unimplemented_sites": v["lift"]["unimplemented_sites"]}
          for m, v in census["modules"].items() if v.get("lift")}
  seen, by_status = set(), {}
  for i in census["imports"]:
    k = (i["dll"], i["name"])
    if k in seen:
      continue
    seen.add(k)
    by_status[i["status"]] = by_status.get(i["status"], 0) + 1
  gaps = {}
  for g in prio["gaps"]:
    p = gaps.setdefault(g["priority"], {})
    p[g["status"]] = p.get(g["status"], 0) + 1
  return {"modules": mods, "distinct_imports_by_status": by_status,
          "gaps_by_priority_and_status": gaps,
          "unmodelled_dlls": [d["dll"] for d in prio["dll_ranking"]
                              if not d["modelled"]],
          "top_dlls": [{k: d[k] for k in ("dll", "names", "best_priority")}
                       for d in prio["dll_ranking"][:8]]}


def flatten(prefix, v, out):
  """Numeric leaves of a nested dict as 'a.b.c' -> number."""
  if isinstance(v, dict):
    for k, x in v.items():
      flatten(f"{prefix}.{k}" if prefix else str(k), x, out)
  elif isinstance(v, (int, float)) and not isinstance(v, bool):
    out[prefix] = v


def gap_keys(prio):
  """'P|dll!name|status' for every gap (to diff gap sets)."""
  return sorted(f"{g['priority']}|{g['dll']}!{g['name']}|{g['status']}"
                for g in prio["gaps"])


def changes(cur, base):
  """Numeric metric deltas and gap-set differences vs a baseline report."""
  a, b = {}, {}
  for sec in ("translation", "runtime_api", "application"):
    flatten(sec, cur[sec], a)
    flatten(sec, base.get(sec, {}), b)
  deltas = {k: [b.get(k), a.get(k)] for k in sorted(set(a) | set(b))
            if a.get(k) != b.get(k)}
  c, p = set(cur["gap_keys"]), set(base.get("gap_keys", []))
  return {"since": base.get("generated"), "metric_deltas": deltas,
          "gaps_resolved_or_changed": sorted(p - c)[:200],
          "gaps_new_or_changed": sorted(c - p)[:200]}


def render(rep):
  """Markdown for the report."""
  T, R, A = rep["translation"], rep["runtime_api"], rep["application"]
  L = ["# Compatibility report", "", f"Generated {rep['generated']}. Three "
       "separate axes; no combined percentage.", "",
       "## 1. Translation correctness (differential, per suite)", "",
       "| suite | records | exact | close | known | wrong | missing | extra |",
       "|---|---|---|---|---|---|---|---|"]
  for n, s in T["suites"].items():
    if "error" in s:
      L.append(f"| {n} | {s['error']} |||||||")
      continue
    L.append(f"| {n} | {s['records']} | {s['exact']} | {s['close']} | "
             f"{s['known']} | {s['silent-wrong']} | {s['missing']} | "
             f"{s['extra']} |")
  L += ["", f"Windows hardware validation: **{T['windows']}**.", "",
        f"Known behavioural discrepancies ({len(T['discrepancies'])} "
        "records, all annotated in `known_divergences.json`):", ""]
  cats = {}
  for d in T["discrepancies"]:
    k = (d["suite"], d["category"], d["status"])
    cats[k] = cats.get(k, 0) + 1
  L += [f"- {s}: {c} ({st}): {n} record(s)" for (s, c, st), n in cats.items()]
  h = R["hle_entries"]
  L += ["", "## 2. Runtime API coverage (HLE)", "",
        f"{R['hle_dlls']} modelled DLLs; entries: " +
        ", ".join(f"{k} {v}" for k, v in h.items()) + ". `stub` and "
        "`declared` are not support.", "",
        f"Game imports verified by a differential fixture: "
        f"{R['game_imports_verified_by_fixture']}.", "",
        "## 3. Application compatibility (game census)", "",
        "| module | functions | instructions | unimplemented sites |",
        "|---|---|---|---|"]
  L += [f"| {m} | {v['functions']} | {v['instructions']} | "
        f"{v['unimplemented_sites']} |" for m, v in A["modules"].items()]
  L += ["", "Distinct imports by status: " + ", ".join(
      f"{k} {v}" for k, v in sorted(A["distinct_imports_by_status"].items())),
        "", "Gaps (statically inferred; unobserved is not unreachable):", ""]
  for p, s in sorted(A["gaps_by_priority_and_status"].items()):
    L.append(f"- {p}: " + ", ".join(f"{k} {v}" for k, v in s.items()))
  L += ["", "Unmodelled DLLs: " + (", ".join(A["unmodelled_dlls"]) or "none"),
        "", "## Changes since the previous baseline", ""]
  c = rep.get("changes")
  if not c:
    L.append("No baseline yet (`--save-baseline` stores one).")
  else:
    L.append(f"Baseline generated {c['since']}.")
    L += ["", "| metric | before | now |", "|---|---|---|"]
    L += [f"| {k} | {v[0]} | {v[1]} |" for k, v in c["metric_deltas"].items()]
    L += ["", f"Gaps resolved or changed: {len(c['gaps_resolved_or_changed'])}"
          f"; new or changed: {len(c['gaps_new_or_changed'])}."]
  return "\n".join(L) + "\n"


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  ap.add_argument("--refresh", action="store_true")
  ap.add_argument("--baseline", default=os.path.join(OUT, "baseline.json"))
  ap.add_argument("--save-baseline", action="store_true")
  a = ap.parse_args()
  if a.refresh:
    py = os.path.join(ROOT, "local/venv/bin/python")
    for s in ("census.py", "census_priority.py"):
      subprocess.run([py, os.path.join(HERE, s)], check=True,
                     capture_output=True)
  census, prio = load("local/census/census.json"), load(
      "local/census/priority.json")
  if census is None or prio is None:
    sys.exit("no census output: run with --refresh")
  rep = {"generated": time.strftime("%Y-%m-%dT%H:%M:%S%z"),
         "translation": translation(), "runtime_api": runtime_api(census),
         "application": application(census, prio),
         "gap_keys": gap_keys(prio)}
  base = load(a.baseline)
  if base:
    rep["changes"] = changes(rep, base)
  os.makedirs(OUT, exist_ok=True)
  with open(os.path.join(OUT, "report.json"), "w") as f:
    json.dump(rep, f, indent=1)
  md = render(rep)
  with open(os.path.join(OUT, "report.md"), "w") as f:
    f.write(md)
  print(md)
  if a.save_baseline:
    if os.path.exists(a.baseline):
      shutil.copy(a.baseline, a.baseline + "." + time.strftime("%Y%m%d%H%M%S"))
    shutil.copy(os.path.join(OUT, "report.json"), a.baseline)
    print("baseline saved:", a.baseline)


if __name__ == "__main__":
  main()
