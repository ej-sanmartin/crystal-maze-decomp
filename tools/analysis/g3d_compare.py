#!/usr/bin/env python3
"""Compares a public Genesis3D tree with WebDriver engine DLL interfaces.

Inputs (all local, never committed): the public source tree, the DLLs
(exports and imports parsed straight from the PE tables) and, optionally,
Ghidra `strings.tsv` exports. Same name does not imply same implementation:
this tool only compares *interfaces* (names, calling convention, stack
argument bytes) and *string/path evidence*; behavior is tested separately
(tools/analysis/g3d_diff_test.py).

Classes for each public prototype and each C-style export:
  match         same name, fastcall, same argument bytes
  abi-changed   same name, but convention or argument bytes differ
  public-only   in the headers, not exported by any given DLL
  export-only   exported C name that the headers do not declare
C++ exports are all export-only by construction (the public API is C) and
are grouped by class.

Usage: g3d_compare.py <genesis-tree> <dll-dir> [--strings-dir DIR] [--out DIR]
"""

from __future__ import annotations

import argparse
import collections
import csv
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent / "binary_inspection"))

import g3d_headers  # noqa: E402
from msvc_names import decode  # noqa: E402
from pe import parse_pe  # noqa: E402
from pe_tables import read_exports, read_imports  # noqa: E402

ENGINE = "wdengine.dll"
DLLS = ["wdengine.dll", "webdriver.dll", "actorobject.dll",
        "ObjectBundle.dll", "Sound.dll", "dx5drv.dll", "dx7drv.dll"]


def load_dll(path: Path) -> dict:
  pe = parse_pe(path.read_bytes())
  return {"exports": [decode(n) for _, n, _ in read_exports(pe)],
          "imports": read_imports(pe)}


def classify(protos, exports) -> dict:
  """Classifies C-decorated exports against public prototypes.

  A plain (undecorated) export of a public name with a variadic prototype is
  cdecl by necessity and counts as a match.
  """
  pub = {p.name: p for p in protos}
  seen, rows = set(), []
  for d in exports:
    if d.kind not in ("c-fastcall", "c-stdcall", "c-cdecl", "c"):
      continue
    p = pub.get(d.name)
    if p is None:
      rows.append((d.name, "export-only", d.convention, d.arg_bytes, None))
      continue
    seen.add(d.name)
    variadic = any(x.strip() == "..." for x in p.params)
    if variadic:
      same = d.convention in ("", "cdecl")
    else:
      same = d.convention == "fastcall" and p.arg_bytes in (None, d.arg_bytes)
    rows.append((d.name, "match" if same else "abi-changed", d.convention,
                 d.arg_bytes, p.arg_bytes))
  for name, p in pub.items():
    if name not in seen:
      rows.append((name, "public-only", "fastcall", None, p.arg_bytes))
  return {"rows": rows, "pub": pub}


def import_usage(protos, modules) -> dict:
  """Which engine imports of each consumer DLL exist in the public API."""
  pub = {p.name: p for p in protos}
  engine = {d.name: d for d in modules[ENGINE]["exports"]}
  out = {}
  for dll, m in modules.items():
    names = m["imports"].get(ENGINE, []) if dll != ENGINE else []
    if not names:
      continue
    c = collections.Counter()
    for raw in names:
      d = decode(raw)
      if d.name not in engine:
        c["not-exported-by-engine"] += 1
      elif d.name in pub:
        p = pub[d.name]
        c["public-match" if p.arg_bytes in (None, d.arg_bytes)
          else "public-abi-changed"] += 1
      else:
        c["engine-only"] += 1
    out[dll] = dict(c, total=len(names))
  return out


def module_of(header: str) -> str:
  parts = header.replace("\\", "/").split("/")
  return parts[0] if len(parts) > 1 else Path(header).stem


def source_paths(strings) -> list:
  """Source-file paths embedded in a binary, relative to its 'Source' dir."""
  out = set()
  for v in strings:
    m = re.search(r"([A-Za-z]:\\[^\x00\n]*?\.(?:c|cpp|h))\b", v)
    if m:
      full = m.group(1)
      out.add(re.split(r"\\Source\\", full, maxsplit=1)[-1].replace("\\", "/"))
  return sorted(out)


def string_evidence(tree: Path, strings_dir: Path) -> dict:
  """Compares embedded source paths and string literals with the tree."""
  pub_files, by_base = {}, {}
  for p in tree.rglob("*"):
    if p.suffix.lower() in (".c", ".cpp"):
      rel = p.relative_to(tree).as_posix().lower()
      pub_files[str(Path(rel).with_suffix(""))] = rel
      by_base[p.stem.lower()] = rel
  lits = set()
  for p in tree.rglob("*"):
    if p.suffix.lower() in (".c", ".h"):
      txt = g3d_headers.strip_comments(p.read_text(errors="replace"))
      for m in re.finditer(r'"((?:[^"\\\n]|\\.)*)"', txt):
        s = m.group(1)
        if len(s) >= 12 and len(re.findall(r"[A-Za-z]{3,}", s)) >= 2:
          lits.add(s.replace("\\n", "\n"))
  out = {"public_c_files": len(pub_files), "public_literals": len(lits),
         "per_dll": {}}
  for dll in DLLS:
    f = strings_dir / dll / "strings.tsv"
    if not f.exists():
      continue
    with f.open(newline="", encoding="utf-8") as fh:
      vals = [r["value"] for r in csv.DictReader(fh, delimiter="\t",
                                                 quoting=csv.QUOTE_NONE)]
    paths = source_paths(vals)
    rel = {}
    for path in paths:
      key = str(Path(path.lower()).with_suffix(""))
      stem_match = pub_files.get(key)
      kind = "not-in-public"
      if stem_match:
        kind = ("same-path" if stem_match == path.lower()
                else "same-stem-ext-changed")
      elif Path(path.lower()).stem in by_base:
        kind = "same-name-other-dir"
      rel[path] = kind
    valset = set(vals)
    out["per_dll"][dll] = {
        "source_paths": rel,
        "literal_hits": sorted(s for s in lits if s.strip() in valset)}
  return out


def main(argv=None) -> int:
  ap = argparse.ArgumentParser(description=__doc__)
  ap.add_argument("tree")
  ap.add_argument("dll_dir")
  ap.add_argument("--strings-dir", default="local/analysis/ghidra_export")
  ap.add_argument("--out", default="local/analysis/g3d_compare")
  a = ap.parse_args(argv)
  protos = g3d_headers.parse_tree(a.tree)
  modules = {n: load_dll(Path(a.dll_dir) / n) for n in DLLS
             if (Path(a.dll_dir) / n).exists()}
  cls = classify(protos, modules[ENGINE]["exports"])
  rows = cls["rows"]
  counts = collections.Counter(r[1] for r in rows)
  by_mod = collections.defaultdict(collections.Counter)
  for name, kind, *_ in rows:
    mod = module_of(cls["pub"][name].header) if name in cls["pub"] else "(none)"
    by_mod[mod][kind] += 1
  cxx = collections.Counter()
  for d in modules[ENGINE]["exports"]:
    if d.kind == "cxx" and d.ok and d.scope:
      cxx[d.scope[-1]] += 1
  ev = string_evidence(Path(a.tree), Path(a.strings_dir))
  summary = {"public_prototypes": len(protos), "classes": dict(counts),
             "by_header_module": {k: dict(v) for k, v in sorted(by_mod.items())},
             "cxx_exports": sum(cxx.values()), "cxx_top_classes":
             cxx.most_common(15), "import_usage": import_usage(protos, modules),
             "strings": {"public_c_files": ev["public_c_files"],
                         "public_literals": ev["public_literals"],
                         "per_dll": {k: {"source_paths": v["source_paths"],
                                         "literal_hits": len(v["literal_hits"])}
                                     for k, v in ev["per_dll"].items()}}}
  out = Path(a.out)
  out.mkdir(parents=True, exist_ok=True)
  (out / "summary.json").write_text(json.dumps(summary, indent=1))
  with (out / "classification.tsv").open("w") as f:
    f.write("name\tclass\tbinary_conv\tbinary_arg_bytes\tpublic_arg_bytes\n")
    for r in sorted(rows):
      f.write("\t".join("" if x is None else str(x) for x in r) + "\n")
  (out / "literal_hits.txt").write_text(
      "\n".join(f"{d}: {s!r}" for d, v in ev["per_dll"].items()
                for s in v["literal_hits"]))
  print(json.dumps(summary, indent=1))
  return 0


if __name__ == "__main__":
  sys.exit(main())
