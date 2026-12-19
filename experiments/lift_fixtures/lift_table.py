#!/usr/bin/env python3
"""Prints a markdown table from lift_check.py JSON results.

Usage: lift_table.py <raw.json> <support.json> <ghidra.json> [arch]
Each column shows the verdict (and exact/close/total when partial).
"""

import json
import sys


def cell(entry):
  """Short text for one result entry."""
  if entry is None:
    return "-"
  v = entry["verdict"]
  if v in ("exact", "close", "WRONG") and "exact" in entry:
    return f"{v} {entry['exact']}+{entry.get('close', 0)}/{entry['n']}"
  return {"COMPILE-FAIL": "no compile"}.get(v, v)


def main() -> int:
  arch = sys.argv[4] if len(sys.argv) > 4 else "arm64"
  cols = [json.load(open(p)) for p in sys.argv[1:4]]
  kernels = sorted({k.split("/")[0] for k in cols[0]})
  print("| Kernel | RetDec | RetDec + support | Ghidra |")
  print("|---|---|---|---|")
  for k in kernels:
    cells = [cell(c.get(f"{k}/{arch}")) for c in cols]
    print(f"| `{k}` | " + " | ".join(cells) + " |")
  return 0


if __name__ == "__main__":
  sys.exit(main())
