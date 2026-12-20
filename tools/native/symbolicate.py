"""Resolves the frames of a CMR Native crash report with atos and the
dSYMs the bundler extracted (local/build/native/<Config>/symbols)."""
import os
import re
import subprocess

FRAME = re.compile(r"^\s+(\d+) (0x[0-9a-f]+) (0x[0-9a-f]+) (\S.*?) (\S+)\+(-?\d+)$")


def dwarf_path(symbols, image):
  """The DWARF file inside the dSYM for `image`, or None."""
  name = os.path.basename(image)
  path = os.path.join(symbols, name + ".dSYM/Contents/Resources/DWARF", name)
  return path if os.path.exists(path) else None


def symbolicate(report, symbols):
  """Returns `report` with every frame line followed by its atos result.

  Frames of images without a dSYM (system libraries, third-party dylibs)
  keep the dladdr symbol the report already has."""
  out = []
  for line in report.splitlines():
    out.append(line)
    m = FRAME.match(line)
    if not m:
      continue
    idx, addr, base, image, _sym, _off = m.groups()
    dwarf = dwarf_path(symbols, image)
    if not dwarf:
      continue
    r = subprocess.run(["atos", "-o", dwarf, "-arch", "arm64", "-l", base, addr],
                       capture_output=True, text=True)
    if r.returncode == 0 and r.stdout.strip():
      out.append(f"      => {r.stdout.strip()}")
  return "\n".join(out)
