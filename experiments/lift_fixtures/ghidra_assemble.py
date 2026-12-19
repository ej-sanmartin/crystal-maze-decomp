#!/usr/bin/env python3
"""Assembles per-function Ghidra decompiler output into per-module C files.

Reads <decomp-dir>/<addr>.c (from tools/analysis ExportDecompile.java, which
ends each file with "// GLOBAL name addr type len access" lines) and writes
<out-dir>/fix1.c .. fix6.c, each starting with ghidra_types.h, so
lift_check.py can score them like any other lifter output.

Ghidra reports untyped data as 1-byte `undefined`; the real access width is
only in p-code. HEURISTIC (not evidence): a global used as `_DAT_x` gets the
width of the gap to the next referenced global (8 -> double, 4 -> float);
`DAT_x` with a 4-byte type becomes an int array filling the gap. Initial
values come from the PE image. Pointer-typed globals are left undeclared on
purpose (32-bit pointers in data cannot be valid 64-bit pointers).

Usage: ghidra_assemble.py <decomp-dir> <out-dir> <pe-image>
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "../../tools/binary_inspection"))
from pe import parse_pe  # noqa: E402

MODULES = {
    1: ["00401000", "004010d0"],
    2: ["004010f0", "00401110", "00401140", "00401160", "004011b0"],
    3: ["004011f0", "00401220", "00401240", "00401270", "00401280"],
    4: ["004012a0"],
    5: ["00401350", "00401300"],  # handler first: f5_guarded calls it
    6: ["00401360", "004013b0", "004013f0"],
}
SKIP = {"ExceptionList"}  # provided by ghidra_types.h


def image_bytes(pe, data, va, n):
  rva = va - pe.image_base
  off = pe.rva_to_offset(rva)
  return data[off:off + n] if off is not None else bytes(n)


def declarations(texts, pe, data):
  """Typed definitions for the data globals referenced by `texts`."""
  globs = {}
  for t in texts:
    for m in re.finditer(r"^// GLOBAL (\S+) ([0-9a-f]+) (.+) (\d+) (\d+)$",
                         t, re.M):
      globs[m.group(1)] = (int(m.group(2), 16), m.group(3))
  addrs = sorted({a for a, _ in globs.values()})
  body = "\n".join(texts)
  out = []
  for name, (addr, typ) in sorted(globs.items(), key=lambda x: x[1][0]):
    if name in SKIP or name.startswith("FUN_") or "ptr" in typ.lower() \
            or "*" in typ or name.startswith("PTR_"):
      continue
    nxt = next((a for a in addrs if a > addr), addr + 8)
    gap = min(nxt - addr, 0x100)
    if re.search(r"\b_" + re.escape(name) + r"\b", body):
      ctype, width = ("double", 8) if gap >= 8 else ("float", 4)
      use = "_" + name
      raw = image_bytes(pe, data, addr, width)
      val = struct.unpack("<d" if width == 8 else "<f", raw)[0]
      out.append(f"static {ctype} {use} = {val!r};")
    else:
      n = max(gap // 4, 1)
      ints = struct.unpack(f"<{n}i", image_bytes(pe, data, addr, 4 * n))
      init = ", ".join(map(str, ints))
      out.append(f"static int {name}[{n}] = {{{init}}};")
  return "\n".join(out)


def main(argv):
  src, dst, image = argv[1], argv[2], argv[3]
  data = open(image, "rb").read()
  pe = parse_pe(data)
  os.makedirs(dst, exist_ok=True)
  for n, addrs in MODULES.items():
    texts = [open(os.path.join(src, a + ".c")).read() for a in addrs
             if os.path.exists(os.path.join(src, a + ".c"))]
    with open(os.path.join(dst, f"fix{n}.c"), "w") as out:
      out.write('#include "ghidra_types.h"\n')
      out.write(declarations(texts, pe, data) + "\n")
      out.write("\n".join(texts))
  return 0


if __name__ == "__main__":
  sys.exit(main(sys.argv))
