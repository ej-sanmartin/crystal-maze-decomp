#!/usr/bin/env python3
"""Compatibility census: what a set of PE32 modules needs from a runtime.

Combines PE tables, Ghidra function lists, capstone instruction metrics,
x86recomp's lifter report (unsupported instruction sites), the HLE registry
of x86recomp (hle_registry.py) and a Wine trace (census_observed.py).
Static facts and dynamic observations are kept in separate fields.

A stub, a partial implementation and a declared-but-empty export are never
counted as supported; a name with no entry is "none".

Usage: census.py [--config tools/recomp/census_cmr.json] [--out local/census]
                 [--no-lift] [--no-observed]
Writes <out>/census.json and <out>/census.md (names and counts only).
"""
import argparse
import collections
import json
import os
import re
import subprocess
import sys

import census_classify as cl
import census_observed as co
import census_pe as cpe
import hle_registry

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
LIFTER = os.path.join(ROOT, "local/build/recomp/x86recomp/tools/lifter/recomp_lift")
DLL_ALIAS = {"msvcrt.dll": "ucrtbase.dll"}  # candidate only, never wired
ORDINALS = {("dsound.dll", "DirectSoundCreate"): "#1",
            ("dsound.dll", "DirectSoundEnumerateA"): "#2",
            ("dsound.dll", "DirectSoundEnumerateW"): "#3",
            ("dsound.dll", "DirectSoundCreate8"): "#11"}


def norm_dll(d):
  d = d.lower()
  return d if "." in d else d + ".dll"


def lift_module(name, path, pe, meta, ghidra, out):
  """Runs the lifter on one image into scratch; keeps only its report."""
  sym = os.path.join(out, "sym", name)
  gen = os.path.join(out, "lift", name)
  os.makedirs(sym, exist_ok=True)
  os.makedirs(gen, exist_ok=True)
  funcs = ghidra or []
  open(os.path.join(sym, "functions.tsv"), "w").write("h\n" + "".join(
      f"{a:08x}\t{a:08x}\t{a + max(s, 1) - 1:08x}\t1\t{int(t)}\t0\t__cdecl\t{n}\n"
      for a, s, n, t in funcs))
  open(os.path.join(sym, "jumptables.tsv"), "w").write("h\n")
  open(os.path.join(sym, "exports.tsv"), "w").write(
      "va\tkind\tordinal\tname\n" + "".join(
          f"{pe.image_base + e['rva']:08X}\tfunc\t{e['ordinal']}\t{e['name'] or ''}\n"
          for e in meta["exports"] if not e["forward"]))
  empty = os.path.join(out, "empty.manifest")
  open(empty, "w").close()
  r = subprocess.run([LIFTER, "--exe", path, "--symbols", sym, "--manifest",
                      empty, "--out", gen], capture_output=True, text=True)
  rep = os.path.join(gen, "lift_report.txt")
  if r.returncode or not os.path.exists(rep):
    return {"error": (r.stderr or r.stdout).strip()[-200:]}
  txt = open(rep).read()
  res = {"functions": int(re.search(r"^functions (\d+)", txt, re.M).group(1)),
         "instructions": int(re.search(r"^instructions (\d+)", txt, re.M).group(1))}
  unimpl, warn, sect = {}, [], None
  for line in txt.splitlines():
    if line.startswith(("unimplemented:", "warnings:")):
      sect = line.split(":")[0]
    elif sect == "unimplemented" and line.strip():
      k, n = line.split()
      unimpl[k] = int(n)
    elif sect == "warnings" and line.strip():
      warn.append(line.strip())
  res.update(unimplemented=unimpl, unimplemented_sites=sum(unimpl.values()),
             warnings=len(warn), warning_sample=warn[:5])
  for f in os.listdir(gen):  # generated source is derived from the game:
    if f != "lift_report.txt":  # keep only the report
      os.remove(os.path.join(gen, f))
  return res


def resolve(dll, name, mods, hle):
  """Resolution of one import -> (status, detail)."""
  d = norm_dll(dll)
  if d in mods:
    exports = mods[d]["exports"]
    ok = any((name == f"#{e['ordinal']}") or e["name"] == name for e in exports)
    return ("internal" if ok else "internal-unresolved"), d
  entry = hle.get((d, name))
  if entry is None and (d, name) in ORDINALS:
    entry = hle.get((d, ORDINALS[(d, name)]))
  if entry:
    return entry["status"], d
  if d in DLL_ALIAS and (DLL_ALIAS[d], name) in hle:
    return "alias-candidate", DLL_ALIAS[d]
  modelled = any(k[0] == d for k in hle)
  return ("none-name-missing" if modelled else "none-dll-unmodelled"), d


def module_summary(name, ent, imps, pe, data, ghidra, strings, hle, mods):
  """Static facts of one module (code metrics need `ghidra`)."""
  s = {"file": ent["path"], "role": ent.get("role", "dll"),
       "meta_only": bool(ent.get("meta_only"))}
  if ghidra:
    s["functions"] = {"ghidra": len(ghidra),
                      "thunks": sum(1 for f in ghidra if f[3]),
                      "bytes": sum(f[1] for f in ghidra)}
  names = {e["name"] for e in mods[name.lower()]["exports"] if e["name"]}
  names |= {n for dd in imps.values() for n, _ in dd}
  dyn_dlls = sorted({x.lower() for x in strings
                     if re.fullmatch(r"[\w\-.]{1,40}\.(dll|drv|acm|ocx)", x, re.I)}
                    - {name.lower()} - {i.lower() for i in imps})
  top = {n for (d, n) in hle if "::" not in n and not n.startswith("#")
         and len(n) > 7}
  s["dynamic"] = {
      "dll_names_in_strings": dyn_dlls,
      "loads_libraries": any(n.startswith("LoadLibrary") or n == "GetProcAddress"
                             for dd in imps.values() for n, _ in dd),
      "api_names_in_strings": sorted((strings & top) - names)[:40]}
  g = []
  for iface, text in cl.DIRECTX_GUIDS.items():
    if cl.guid_bytes(text) in data:
      g.append(iface)
  s["guids_present"] = g
  magic = sum(1 for i in range(0, len(data) - 3, 4)
              if data[i:i + 4] in (b"\x20\x05\x93\x19", b"\x21\x05\x93\x19",
                                   b"\x22\x05\x93\x19"))
  s["msvc_funcinfo_magic"] = magic
  return s


def build(cfg, out, hle_src, lift=True, observed=True):
  """Runs the census; returns the result dict."""
  hle = hle_registry.scan(hle_src)
  hle_names = {k: v for k, v in hle.items()}
  fixture_imps = set()
  for f in cfg["fixtures"]:
    p = os.path.join(ROOT, f)
    if os.path.exists(p):
      _, _, im, _ = cpe.load_module(p)
      fixture_imps |= {(norm_dll(d), n) for d, v in im.items() for n, _ in v}
  loaded = {}
  for ent in cfg["modules"]:
    p = os.path.join(ROOT, ent["path"])
    if os.path.exists(p):
      loaded[ent["name"]] = (ent, p) + cpe.load_module(p)
  mods = {n.lower(): {"exports": v[3]["exports"]} for n, v in loaded.items()}
  obs = None
  if observed:
    log = os.path.join(ROOT, cfg["observed_log"])
    obs = co.observe(log) if os.path.exists(log) else None
  res = {"modules": {}, "imports": [], "observed": {
      "log": obs and obs["log"], "loads": obs and obs["loads"],
      "first_beginscene_line": obs and obs["first_beginscene_line"]}}
  for name, (ent, path, pe, meta, imps, data) in loaded.items():
    gdir = os.path.join(ROOT, cfg["ghidra_export_root"], ent.get("ghidra", "-"))
    ghidra = None if ent.get("meta_only") else cpe.ghidra_functions(gdir)
    strings = cpe.ascii_strings(data)
    m = module_summary(name, ent, imps, pe, data, ghidra, strings, hle, mods)
    m["pe"] = {k: meta[k] for k in ("bytes", "dll", "machine", "image_base",
                                     "relocs_stripped", "has_relocs", "has_tls",
                                     "sections")}
    m["exports"] = {"total": len(meta["exports"]),
                    "named": sum(1 for e in meta["exports"] if e["name"]),
                    "ordinal_only": sum(1 for e in meta["exports"] if not e["name"]),
                    "forwarded": [e["forward"] for e in meta["exports"] if e["forward"]]}
    iat_calls = {}
    if ghidra:
      c, fams, iat_calls, covered = cpe.analyze_code(pe, data, ghidra)
      m["code"] = dict(c)
      m["code"]["bytes_covered"] = covered
      m["families"] = {k: {"count": sum(v.values()), "top": v.most_common(8)}
                       for k, v in fams.items()}
    if lift and ghidra:
      m["lift"] = lift_module(name, path, pe, meta, ghidra, out)
    cnt = collections.Counter()
    rows = [(d, n, slot, "static") for d, v in imps.items() for n, slot in v]
    rows += [(d, n, None, "delay") for d, n in meta["delay_imports"]]
    for d, n, slot, kind in rows:
      st, det = resolve(d, n, mods, hle_names)
      ob = None
      if obs:
        alias = ORDINALS.get((norm_dll(d), n))
        ob = obs["api"].get(norm_dll(d), {}).get(n)
      rec = {"module": name, "dll": norm_dll(d), "name": n, "kind": kind,
             "status": st, "category": ("archive module" if norm_dll(d) in mods
                          else cl.category(d, n)),
             "call_sites": iat_calls.get(slot, 0) if slot else 0,
             "verified_by_fixture": (norm_dll(d), n) in fixture_imps
             and st in ("implemented", "partial"),
             "observed": ob}
      res["imports"].append(rec)
      cnt[st] += 1
    m["imports"] = {"total": len(rows), "by_status": dict(cnt),
                    "dlls": sorted({norm_dll(r[0]) for r in rows}),
                    "ordinal": sum(1 for r in rows if r[1].startswith("#")),
                    "delay": len(meta["delay_imports"])}
    m["exceptions"] = {
        "apis": sorted({n for _, v in imps.items() for n, _ in v
                        if cl.is_exception_api(n)}),
        "fs0_accesses": m["code"].get("fs0_access", 0) if "code" in m else None,
        "divides": m["code"].get("divide", 0) if "code" in m else None}
    res["modules"][name] = m
  if obs:
    res["observed"]["api_counts"] = {d: len(a) for d, a in obs["api"].items()}
    res["observed"]["api"] = obs["api"]
    res["observed"]["unmapped_top"] = obs["unmapped_top"]
  res["hle"] = {"dlls": sorted({k[0] for k in hle}),
                "by_status": dict(collections.Counter(v["status"] for v in hle.values()))}
  res["graph"] = graph(res)
  return res


def graph(res):
  """Module -> DLL edges with import counts and unresolved internal ones."""
  edges = collections.defaultdict(lambda: collections.Counter())
  for r in res["imports"]:
    e = edges[(r["module"], r["dll"])]
    e["imports"] += 1
    e[r["status"]] += 1
  return [{"from": a, "to": b, **dict(c)} for (a, b), c in sorted(edges.items())]


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  ap.add_argument("--config", default=os.path.join(HERE, "census_cmr.json"))
  ap.add_argument("--out", default=os.path.join(ROOT, "local/census"))
  ap.add_argument("--hle-src", default=hle_registry.DEFAULT_SRC)
  ap.add_argument("--no-lift", action="store_true")
  ap.add_argument("--no-observed", action="store_true")
  a = ap.parse_args()
  os.makedirs(a.out, exist_ok=True)
  res = build(json.load(open(a.config)), a.out, a.hle_src, not a.no_lift,
              not a.no_observed)
  json.dump(res, open(os.path.join(a.out, "census.json"), "w"), indent=1)
  import census_md
  open(os.path.join(a.out, "census.md"), "w").write(census_md.render(res))
  print("wrote", os.path.join(a.out, "census.json"))
  return 0


if __name__ == "__main__":
  sys.exit(main())
