#!/usr/bin/env python3
"""Reachability and prioritization of the census gaps (Phase 3).

Reads census.json and classifies every import that is not fully
implemented by the evidence available for it. Static and dynamic evidence
stay in separate fields; an unobserved import is "no evidence", never
"unreachable".

  P0  required for process initialization: imported by Maze.exe, or by a
      module the trace shows loaded before the first DirectDraw load
  P1  graphics/middleware initialization: imported by a module loaded
      after that point, or an API called before the first BeginScene
  P2  observed during normal execution (API called after BeginScene)
  P3  optional or uncommon: named only in strings (dynamic) or by a module
      whose role is flagged in `priority_notes` (loaded, no traffic seen)
  P4  no evidence of runtime use: module never seen loaded in the trace

Usage: census_priority.py [--census local/census/census.json]
       [--config census_cmr.json] [--out local/census]
Writes priority.json and priority.md (with a Mermaid dependency graph).
"""
import argparse
import collections
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
WEIGHT = {"P0": 5, "P1": 4, "P2": 3, "P3": 1.5, "P4": 0.5}
# Relative effort (1 easy .. 5 hard) with the reason; by DLL, else category.
EFFORT = {
    "msvcrt.dll": (2, "C runtime; many small functions, some data exports"),
    "msvcp60.dll": (5, "MSVC6 C++ STL/iostream/locale ABI (mangled names)"),
    "atl.dll": (5, "ActiveX hosting by ordinal; needs the original semantics"),
    "msacm32.dll": (4, "codec driver model"),
    "avifil32.dll": (4, "AVI container API"),
    "wininet.dll": (2, "can fail gracefully offline; semantics of failure unknown"),
    "ws2_32.dll": (2, "sockets; ordinal imports"),
    "iphlpapi.dll": (1, "single query"),
    "winmm.dll": (2, "mixer/time/wave entry points"),
    "gdi32.dll": (3, "drawing/DC semantics"),
    "ddraw.dll": (3, "legacy v1 interfaces, clipper"),
    "dsound.dll": (1, "export aliases for existing implementation"),
    "dinput.dll": (3, "legacy DirectInput"),
    "shlwapi.dll": (1, "path helpers"),
    "oleaut32.dll": (3, "BSTR/VARIANT/SAFEARRAY by ordinal"),
    "ole32.dll": (3, "COM runtime"),
}
DEFAULT_EFFORT = (2, "Win32 wrapper")


def module_phase(mod, loads, first_ddraw):
  """'p0' / 'p1' / None for a module from the load order."""
  line = loads.get(mod.lower())
  if line is None:
    return None
  return "p0" if line < first_ddraw else "p1"


def classify(census, notes):
  """Returns the list of gap records."""
  loads = {m: ln for m, ln in census["observed"]["loads"] or []}
  first_ddraw = loads.get("ddraw.dll", 10 ** 12)
  scene = census["observed"]["first_beginscene_line"] or 10 ** 12
  mods = census["modules"]
  gaps = {}
  for r in census["imports"]:
    if r["status"] in ("implemented", "internal"):
      continue
    key = (r["dll"], r["name"])
    g = gaps.setdefault(key, {
        "dll": r["dll"], "name": r["name"], "status": r["status"],
        "category": r["category"], "modules": [], "call_sites": 0,
        "static_evidence": [], "observed": r["observed"], "prio": []})
    g["modules"].append(r["module"])
    g["call_sites"] += r["call_sites"]
    mod = r["module"]
    if r["module"] == "Maze.exe":
      g["static_evidence"].append("imported by the executable")
      g["prio"].append("P0")
    else:
      ph = module_phase(mod, loads, first_ddraw)
      cap = notes.get(mod.lower(), {}).get("priority_cap")
      if ph == "p0":
        g["static_evidence"].append(f"imported by {mod} (loaded before ddraw)")
        g["prio"].append("P0")
      elif ph == "p1":
        g["static_evidence"].append(f"imported by {mod} (loaded after ddraw)")
        g["prio"].append(cap or "P1")
      else:
        g["static_evidence"].append(f"imported by {mod} (never seen loaded)")
        g["prio"].append("P4")
    ob = r["observed"]
    if ob:
      g["prio"].append("P1" if ob["first_line"] < scene else "P2")
  out = []
  for g in gaps.values():
    g["priority"] = min(g["prio"], key=lambda p: int(p[1]))
    g["observed_evidence"] = g.pop("observed")
    del g["prio"]
    out.append(g)
  # Strings-only candidates (dynamic, not in any import table): P3.
  seen = {(g["dll"], g["name"]) for g in out}
  for mname, m in mods.items():
    for api in m["dynamic"]["api_names_in_strings"]:
      out.append({"dll": "(dynamic)", "name": api, "status": "string-only",
                  "category": "dynamic", "modules": [mname], "call_sites": 0,
                  "static_evidence": [f"name appears in strings of {mname}"],
                  "observed_evidence": None, "priority": "P3"})
  return out


def effort(g):
  return EFFORT.get(g["dll"], DEFAULT_EFFORT)


def rank_dlls(gaps):
  """DLL-level ranking: priority weight x impact / effort."""
  by = collections.defaultdict(list)
  for g in gaps:
    if g["status"] in ("none-name-missing", "none-dll-unmodelled",
                       "alias-candidate", "declared", "internal-unresolved"):
      by[g["dll"]].append(g)
  rows = []
  for dll, gs in by.items():
    best = min(gs, key=lambda g: int(g["priority"][1]))["priority"]
    sites = sum(g["call_sites"] for g in gs)
    obs = sum(g["observed_evidence"]["count"] for g in gs if g["observed_evidence"])
    e, why = effort({"dll": dll})
    impact = len(gs) + math.sqrt(sites) + (3 if obs else 0)
    rows.append({"dll": dll, "names": len(gs), "call_sites": sites,
                 "observed_calls": obs, "best_priority": best,
                 "effort": e, "effort_note": why,
                 "score": round(WEIGHT[best] * impact / e, 1),
                 "modelled": any(g["status"] != "none-dll-unmodelled" for g in gs)})
  return sorted(rows, key=lambda r: -r["score"])


def mermaid(census):
  """Module dependency graph; colour = share of imports implemented."""
  disp = {m.lower(): m for m in census["modules"]}
  mods = set(disp)
  lines = ["```mermaid", "graph LR"]
  tot = collections.defaultdict(collections.Counter)
  for r in census["imports"]:
    tot[r["dll"]][r["status"]] += 1
  for m in census["modules"]:
    lines.append(f'  {m.replace(".", "_")}["{m}"]')
  seen = set()
  for e in census["graph"]:
    a = e["from"].replace(".", "_")
    b = disp.get(e["to"], e["to"]).replace(".", "_")
    if e["to"] not in mods:
      c = tot[e["to"]]
      ok = c["implemented"] / max(1, sum(c.values()))
      cls = "good" if ok >= 0.9 else "part" if ok > 0.2 else "bad"
      if b not in seen:
        lines.append(f'  {b}(["{e["to"]}"]):::{cls}')
        seen.add(b)
    lines.append(f"  {a} -->|{e['imports']}| {b}")
  lines += ["  classDef good fill:#cfc;", "  classDef part fill:#ffc;",
            "  classDef bad fill:#fcc;", "```"]
  return "\n".join(lines)


def render(gaps, ranks, census):
  cnt = collections.Counter((g["priority"], g["status"]) for g in gaps)
  L = ["# Gap prioritization", "",
       "Static evidence (import tables, strings) and observed evidence "
       "(Wine trace) are separate columns. Win32 calls are not observable, "
       "so most gaps have static evidence only.", "",
       "## Gaps by priority and status (unique names per module set)", "",
       "| priority | name missing | DLL unmodelled | alias candidate | partial "
       "| stub | declared | string-only |", "|---|---:|---:|---:|---:|---:|---:|---:|"]
  for p in sorted(WEIGHT):
    c = lambda s: cnt[(p, s)]
    L.append(f"| {p} | {c('none-name-missing')} | {c('none-dll-unmodelled')} | "
             f"{c('alias-candidate')} | {c('partial')} | {c('stub')} | "
             f"{c('declared')} | {c('string-only')} |")
  L += ["", "## Top DLL-level gaps (score = priority weight x impact / effort)",
        "", "| # | dll | best prio | names | call sites | observed calls | "
        "effort | note |", "|---:|---|---|---:|---:|---:|---:|---|"]
  for i, r in enumerate(ranks[:15], 1):
    L.append(f"| {i} | {r['dll']} | {r['best_priority']} | {r['names']} | "
             f"{r['call_sites']} | {r['observed_calls']} | {r['effort']} | "
             f"{r['effort_note']} |")
  L += ["", "## Top observed gaps (called in the trace, not fully implemented)",
        "", "| api | status | observed calls | first line | priority |",
        "|---|---|---:|---:|---|"]
  ob = sorted((g for g in gaps if g["observed_evidence"]),
              key=lambda g: -g["observed_evidence"]["count"])
  for g in ob[:15]:
    o = g["observed_evidence"]
    L.append(f"| {g['dll']}!{g['name']} | {g['status']} | {o['count']} | "
             f"{o['first_line']} | {g['priority']} |")
  L += ["", "## Module dependency graph", "", mermaid(census)]
  return "\n".join(L) + "\n"


def observed_gaps(census, hle_status):
  """Observed API names with no entry or a weak one (even if never imported:
  COM methods are reached through vtables, not import tables)."""
  out = []
  for dll, api in census["observed"].get("api", {}).items():
    for name, o in api.items():
      st = hle_status.get((dll, name), "none")
      if st not in ("implemented",):
        out.append({"dll": dll, "name": name, "status": st if st != "none"
                    else "none-name-missing", "category": "com-method",
                    "modules": ["(vtable call)"], "call_sites": 0,
                    "static_evidence": [], "observed_evidence": o,
                    "priority": "P1" if o["first_line"] < (
                        census["observed"]["first_beginscene_line"] or 1e12)
                    else "P2"})
  return out


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  ap.add_argument("--census", default=os.path.join(ROOT, "local/census/census.json"))
  ap.add_argument("--config", default=os.path.join(HERE, "census_cmr.json"))
  ap.add_argument("--out", default=os.path.join(ROOT, "local/census"))
  a = ap.parse_args()
  census = json.load(open(a.census))
  notes = json.load(open(a.config)).get("priority_notes", {})
  sys.path.insert(0, HERE)
  import hle_registry
  hs = {k: v["status"] for k, v in hle_registry.scan(hle_registry.DEFAULT_SRC).items()}
  gaps = classify(census, notes)
  have = {(g["dll"], g["name"]) for g in gaps}
  gaps += [g for g in observed_gaps(census, hs) if (g["dll"], g["name"]) not in have]
  ranks = rank_dlls(gaps)
  json.dump({"gaps": gaps, "dll_ranking": ranks},
            open(os.path.join(a.out, "priority.json"), "w"), indent=1)
  open(os.path.join(a.out, "priority.md"), "w").write(render(gaps, ranks, census))
  print("wrote priority.json,", len(gaps), "gaps")
  return 0


if __name__ == "__main__":
  sys.exit(main())
