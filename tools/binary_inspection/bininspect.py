#!/usr/bin/env python3
"""Generic binary inspection CLI.

Subcommands: hexdump, entropy, strings, magic, pe, container, glyphs.
Run `python3 tools/binary_inspection/bininspect.py <cmd> --help`.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from containers import inspect_tagged_container, parse_glyph_table  # noqa: E402
from hexview import (ascii_strings, entropy, entropy_blocks,  # noqa: E402
                     hexdump, utf16_strings)
from magic import compiler_hints, packer_hints, sniff  # noqa: E402
from pe import parse_pe  # noqa: E402
from pe_tables import (read_debug, read_exports, read_imports,  # noqa: E402
                       read_resource_types, read_rich)


def pe_report(path: Path) -> dict:
  """Builds a JSON-serializable PE summary for `path`."""
  data = path.read_bytes()
  pe = parse_pe(data)
  rich = read_rich(pe)
  imports = read_imports(pe)
  return {
      "file": path.name,
      "size": len(data),
      "sha256": hashlib.sha256(data).hexdigest(),
      "machine": pe.machine_name,
      "kind": "dll" if pe.is_dll else "exe",
      "pe32_plus": pe.is_pe32_plus,
      "timestamp_utc": pe.utc_time,
      "entry_rva": hex(pe.entry_rva),
      "image_base": hex(pe.image_base),
      "subsystem": pe.subsystem,
      "os_version": pe.os_version,
      "data_dirs": {k: [hex(a), hex(b)] for k, (a, b) in pe.data_dirs.items()},
      "sections": [{"name": s.name, "va": hex(s.virtual_address),
                    "vsize": hex(s.virtual_size), "raw_off": hex(s.raw_offset),
                    "raw_size": hex(s.raw_size), "flags": s.flags,
                    "entropy": round(s.entropy, 2)} for s in pe.sections],
      "imports": imports,
      "exports": [{"ordinal": o, "name": n, "rva": hex(r)}
                  for o, n, r in read_exports(pe)],
      "pdb": read_debug(pe),
      "resource_types": read_resource_types(pe),
      "compiler": compiler_hints(pe, rich),
      "packer_hints": packer_hints(pe),
  }


def main(argv=None) -> int:
  ap = argparse.ArgumentParser(description=__doc__)
  sub = ap.add_subparsers(dest="cmd", required=True)
  p = sub.add_parser("hexdump")
  p.add_argument("file")
  p.add_argument("--offset", type=lambda x: int(x, 0), default=0)
  p.add_argument("--length", type=lambda x: int(x, 0), default=256)
  p = sub.add_parser("entropy")
  p.add_argument("file")
  p.add_argument("--block", type=int, default=4096)
  p = sub.add_parser("strings")
  p.add_argument("file")
  p.add_argument("--min", type=int, default=5)
  p.add_argument("--utf16", action="store_true")
  p = sub.add_parser("magic")
  p.add_argument("file")
  p = sub.add_parser("pe")
  p.add_argument("file")
  p = sub.add_parser("container")
  p.add_argument("file")
  p = sub.add_parser("glyphs")
  p.add_argument("file")
  args = ap.parse_args(argv)

  path = Path(args.file)
  if args.cmd == "pe":
    print(json.dumps(pe_report(path), indent=2))
    return 0
  data = path.read_bytes()
  if args.cmd == "container":
    print(inspect_tagged_container(data))
  elif args.cmd == "glyphs":
    header, glyphs = parse_glyph_table(data)
    print("header", header, "glyphs", len(glyphs))
  elif args.cmd == "hexdump":
    print(hexdump(data[args.offset:args.offset + args.length], args.offset))
  elif args.cmd == "entropy":
    print(f"overall {entropy(data):.3f} bits/byte over {len(data)} bytes")
    for off, e in entropy_blocks(data, args.block):
      print(f"{off:08x} {e:5.2f} " + "#" * int(e * 5))
  elif args.cmd == "strings":
    it = utf16_strings if args.utf16 else ascii_strings
    for off, text in it(data, args.min):
      print(f"{off:08x} {text}")
  elif args.cmd == "magic":
    print(sniff(data[:16]))
  return 0


if __name__ == "__main__":
  sys.exit(main())
