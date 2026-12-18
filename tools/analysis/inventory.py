#!/usr/bin/env python3
"""Inventories a directory tree: hashes, signatures, PE summaries.

Usage:
  inventory.py <root> [--json out.json] [--pe-table]

Never executes any file; only reads bytes.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
from collections import Counter
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] /
                       "binary_inspection"))

from binreader import BinaryReadError  # noqa: E402
from magic import packer_hints, sniff  # noqa: E402
from pe import parse_pe  # noqa: E402
from pe_tables import read_exports, read_imports  # noqa: E402


def describe(path: Path, root: Path) -> dict:
  """Returns a record with size, sha256, sniffed type, and PE facts."""
  data = path.read_bytes()
  rec = {
      "path": str(path.relative_to(root)),
      "size": len(data),
      "sha256": hashlib.sha256(data).hexdigest(),
      "ext": path.suffix.lower(),
      "type": sniff(data[:16]),
  }
  if rec["type"] == "dos/pe executable":
    try:
      pe = parse_pe(data)
      rec["pe"] = {
          "kind": "dll" if pe.is_dll else "exe",
          "machine": pe.machine_name,
          "timestamp_utc": pe.utc_time,
          "linker": pe.linker,
          "sections": [s.name for s in pe.sections],
          "imports": sorted(read_imports(pe)),
          "n_exports": len(read_exports(pe)),
          "packer_hints": packer_hints(pe),
      }
    except (BinaryReadError, ValueError, OSError) as e:
      rec["pe_error"] = str(e)
  return rec


def main(argv=None) -> int:
  ap = argparse.ArgumentParser(description=__doc__)
  ap.add_argument("root")
  ap.add_argument("--json")
  ap.add_argument("--pe-table", action="store_true")
  args = ap.parse_args(argv)
  root = Path(args.root)
  records = [describe(p, root) for p in sorted(root.rglob("*"))
             if p.is_file()]
  if args.json:
    Path(args.json).write_text(json.dumps(records, indent=1))
  by_ext = Counter(r["ext"] or "(none)" for r in records)
  print(f"{len(records)} files; by extension: "
        + ", ".join(f"{k}:{v}" for k, v in by_ext.most_common()))
  print("by sniffed type: " + ", ".join(
      f"{k}:{v}" for k, v in Counter(r["type"] for r in records).items()))
  if args.pe_table:
    for r in records:
      if "pe" in r:
        p = r["pe"]
        print(f"{r['path']}\t{r['size']}\t{p['kind']}\t{p['timestamp_utc']}"
              f"\t{r['sha256']}\t{'PACKED' if p['packer_hints'] else '-'}")
  return 0


if __name__ == "__main__":
  sys.exit(main())
