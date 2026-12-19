#!/usr/bin/env python3
"""Reports COM interface usage per binary from a typelib_dump TSV.

For each interface/coclass GUID in the dump, searches the raw bytes of each
given binary for the GUID (little-endian COM layout) and reports which
binaries embed which IIDs, with virtual addresses. This is evidence of
*reference*, not of calls: an embedded IID usually means QueryInterface or
an ATL smart pointer for that interface.

Optionally writes `<va>\t<label>` pairs (IID_<name>) for import into
reverse-engineering tools, and a per-interface method-slot table.

Usage: typelib_report.py <typelib.tsv> <binary> [<binary>...]
                         [--labels FILE] [--slots FILE]
"""

import argparse
import os
import struct
import sys
from typing import Dict, List, Tuple

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..",
                                "binary_inspection"))
from pe import parse_pe  # noqa: E402

NULL_GUID = "{00000000-0000-0000-0000-000000000000}"


def guid_bytes(text: str) -> bytes:
  """COM in-memory layout of "{XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX}"."""
  p = text.strip("{}").split("-")
  return (struct.pack("<IHH", int(p[0], 16), int(p[1], 16), int(p[2], 16))
          + bytes.fromhex(p[3] + p[4]))


def load_types(path: str) -> List[Tuple[str, str, str]]:
  """Returns [(name, guid, kind)] for GUID-bearing types in the dump."""
  out = []
  for line in open(path, encoding="utf-8", errors="replace"):
    f = line.rstrip("\n").split("\t")
    if f[0] == "TYPE" and f[2] != NULL_GUID and f[2].startswith("{"):
      out.append((f[1], f[2], f[3]))
  return out


def file_va(pe, offset: int) -> int:
  """Virtual address of a file offset (0 if not inside a section)."""
  for s in pe.sections:
    if s.raw_offset <= offset < s.raw_offset + s.raw_size:
      return pe.image_base + s.virtual_address + offset - s.raw_offset
  return 0


def scan(binary: str, types) -> Dict[str, List[int]]:
  """{type name: [va, ...]} for every GUID occurrence in `binary`."""
  data = open(binary, "rb").read()
  pe = parse_pe(data)
  hits: Dict[str, List[int]] = {}
  for name, guid, _ in types:
    needle, start = guid_bytes(guid), 0
    while True:
      i = data.find(needle, start)
      if i < 0:
        break
      hits.setdefault(name, []).append(file_va(pe, i))
      start = i + 1
  return hits


def slot_table(path: str):
  """Yields (interface, oVft, method, memid, returns) for vtable methods."""
  for line in open(path, encoding="utf-8", errors="replace"):
    f = line.rstrip("\n").split("\t")
    if f[0] == "FUNC" and int(f[6]) >= 28 and not f[1].startswith("_"):
      yield f[1], int(f[6]), f[2], int(f[3]), f[8]


def main() -> int:
  ap = argparse.ArgumentParser(description=__doc__)
  ap.add_argument("typelib")
  ap.add_argument("binaries", nargs="+")
  ap.add_argument("--labels")
  ap.add_argument("--slots")
  a = ap.parse_args()
  types = load_types(a.typelib)
  print(f"{len(types)} GUID-bearing types in {a.typelib}")
  labels = []
  for b in a.binaries:
    hits = scan(b, types)
    names = sorted(hits)
    print(f"{os.path.basename(b)}: {len(names)} referenced: "
          + ", ".join(names))
    for n in names:
      labels += [(va, "IID_" + n) for va in hits[n] if va]
  if a.labels:
    with open(a.labels, "w") as f:
      f.writelines(f"{va:08x}\t{n}\n" for va, n in sorted(labels))
  if a.slots:
    with open(a.slots, "w") as f:
      f.write("interface\tovft\tmethod\tmemid\treturns\n")
      f.writelines("\t".join(map(str, r)) + "\n" for r in slot_table(a.typelib))
  return 0


if __name__ == "__main__":
  sys.exit(main())
