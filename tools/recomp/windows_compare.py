#!/usr/bin/env python3
"""Compares results from real Windows with the Wine/Rosetta references and
the native recompiled builds (macOS side of the Windows validation).

Usage: windows_compare.py <windows_results.zip|dir> [--out DIR]
Writes compare.json and compare.md to --out (default local/windows).
Annotations are NOT applied: the point is to see every raw difference,
including those known_divergences.json blames on Rosetta/Wine. Nothing is
reported as a Windows validation unless the results carry
host.valid_reference (genuine Windows on x86-64).
"""
import argparse
import json
import os
import sys
import tempfile
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
sys.path.insert(0, HERE)
import difftest  # noqa: E402
import regress  # noqa: E402


def load(src):
  """Returns (dir, results dict) of a results zip or directory."""
  if os.path.isfile(src):
    d = tempfile.mkdtemp(prefix="cmr_win_")
    with zipfile.ZipFile(src) as z:
      z.extractall(d)
    src = d
  with open(os.path.join(src, "windows_results.json")) as f:
    return src, json.load(f)


def read(path):
  """File text, or None if missing."""
  if not os.path.exists(path):
    return None
  with open(path, errors="replace") as f:
    return f.read()


def counts(rep):
  """The status counters of a difftest report as a compact dict."""
  t = rep["total"]
  c = {k: t.get(k, 0) for k in
       ("exact", "close", "known", "silent-wrong", "missing")}
  c["extra"] = len(rep["extra"])
  return c


def divergent(rep):
  """Names (kernel/input) of records that are not exact."""
  return sorted(f"{r['name']} {r['input']}" for r in rep["records"]
                if r["status"] != "exact")


def compare_suite(name, win_text, doc):
  """Windows (reference) vs the Wine run and vs the native build."""
  out = {"windows_status": doc["status"], "windows_records": doc.get(
      "records", 0)}
  wine_ref, _, _ = regress.SUITES[name]
  for label, path in (
      ("wine_rosetta", os.path.join(ROOT, wine_ref)),
      ("native_recomp", os.path.join(ROOT, "local/recomp", name,
                                     "native.txt"))):
    text = read(path)
    if text is None:
      out[label] = {"error": f"missing {os.path.relpath(path, ROOT)}"}
      continue
    rep = difftest.build_report(win_text, text, label, [])
    out[label] = {"counts": counts(rep), "divergent": divergent(rep)[:40]}
  return out


def render(doc):
  """Markdown summary."""
  h = doc["host"]
  L = ["# Windows validation comparison", ""]
  if h["valid_reference"]:
    L.append(f"Host: genuine Windows x86-64 ({h['release']}, {h['cpu']}).")
  else:
    L.append("**NOT a Windows x86-64 validation**: the results were "
             f"produced on `{h['system']}/{h['architecture']}` "
             f"(wine={h['wine']}, runner={h['runner']}).")
  L += ["", "Reference = the Windows run. Counts are records per status; "
        "no annotations are applied.", "",
        "| suite | candidate | exact | close | known | wrong | missing | "
        "extra |", "|---|---|---|---|---|---|---|---|"]
  for s, r in doc["suites"].items():
    for lab in ("wine_rosetta", "native_recomp"):
      c = r.get(lab, {})
      if "counts" not in c:
        L.append(f"| {s} | {lab} | {c.get('error', 'n/a')} |||||| |")
        continue
      n = c["counts"]
      L.append(f"| {s} | {lab} | {n['exact']} | {n['close']} | {n['known']}"
               f" | {n['silent-wrong']} | {n['missing']} | {n['extra']} |")
  L.append("")
  for s, r in doc["suites"].items():
    for lab in ("wine_rosetta", "native_recomp"):
      d = r.get(lab, {}).get("divergent")
      if d:
        L += [f"## {s} vs {lab}: divergent records (first {len(d)})", ""]
        L += [f"- `{x}`" for x in d] + [""]
  return "\n".join(L) + "\n"


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  ap.add_argument("results")
  ap.add_argument("--out", default=os.path.join(ROOT, "local/windows"))
  a = ap.parse_args()
  d, res = load(a.results)
  doc = {"host": res["host"], "suites": {}}
  for name, sdoc in res["suites"].items():
    if name not in regress.SUITES:
      continue
    text = read(os.path.join(d, name + ".txt"))
    if text is None or sdoc["status"] in ("bundle-corrupt", "launch-failed"):
      doc["suites"][name] = {"windows_status": sdoc["status"]}
      continue
    doc["suites"][name] = compare_suite(name, text, sdoc)
  os.makedirs(a.out, exist_ok=True)
  with open(os.path.join(a.out, "compare.json"), "w") as f:
    json.dump(doc, f, indent=1)
  md = render(doc)
  with open(os.path.join(a.out, "compare.md"), "w") as f:
    f.write(md)
  print(md)


if __name__ == "__main__":
  main()
