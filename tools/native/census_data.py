#!/usr/bin/env python3
"""Writes the compatibility data the native app displays (Resources/*.tsv).

  hle.tsv     dll<TAB>name<TAB>status   source-scan status of every HLE entry
              (implemented / partial / stub / declared): a heuristic, see
              tools/recomp/hle_registry.py.
  census.tsv  priority<TAB>dll<TAB>name<TAB>status<TAB>category   the
              prioritised API gaps of the commercial game's census (names of
              public Win32 APIs only; no module names, no addresses). Empty
              when no census has been generated.

The app shows census rows as *known requirements*, never as evidence of
working behaviour. Usage: census_data.py OUT_DIR
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
sys.path.insert(0, os.path.join(ROOT, "tools/recomp"))
import hle_registry  # noqa: E402


def write(out_dir):
  os.makedirs(out_dir, exist_ok=True)
  reg = hle_registry.scan(hle_registry.DEFAULT_SRC)
  with open(os.path.join(out_dir, "hle.tsv"), "w") as f:
    for (dll, name), e in sorted(reg.items()):
      f.write(f"{dll}\t{name}\t{e['status']}\n")
  rows = 0
  path = os.path.join(ROOT, "local/census/priority.json")
  with open(os.path.join(out_dir, "census.tsv"), "w") as f:
    if os.path.exists(path):
      for g in json.load(open(path))["gaps"]:
        f.write("\t".join([g["priority"], g["dll"], g["name"], g["status"],
                           g.get("category", "")]) + "\n")
        rows += 1
  return len(reg), rows


if __name__ == "__main__":
  n, r = write(sys.argv[1])
  print(f"hle.tsv: {n} entries, census.tsv: {r} requirements")
