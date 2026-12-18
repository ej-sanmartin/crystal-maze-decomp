"""Structural (header-only) inspectors for resource formats seen in research.

Nothing here decodes, decrypts, or decompresses payloads. The functions
report layout facts only: textual header fields, marker offsets, and the
plain little-endian font table.
"""

from __future__ import annotations

import re
from dataclasses import dataclass
from typing import List, Optional, Tuple

from binreader import BinaryReader, BinaryReadError

_WLD3 = re.compile(rb"^WLD3\.([A-Za-z0-9]{1,8}) ([^\r\n]*)\r\n"
                   rb"([^\r\n]*)\n\r\n([^\r\n]*)\r\n\.START\n", re.S)


@dataclass
class TaggedContainer:
  """Layout facts of a text-headed container file."""
  kind: str            # e.g. 'png', 'cab' (from the magic line)
  banner: str          # human-readable description line
  tool_line: str       # converter/timestamp line
  extra_line: str      # optional line before .START (often empty)
  start_offset: int    # offset just after the '.START\n' marker
  body_marker: Optional[int]  # offset of '.BODY' or None
  size: int


def inspect_tagged_container(data: bytes) -> TaggedContainer:
  """Parses the text header of a 'WLD3.<kind>' style container.

  Args:
    data: Complete file contents.
  Returns:
    Header facts; the payload is not interpreted.
  Raises:
    BinaryReadError: if the header does not match the expected shape.
  """
  m = _WLD3.match(data[:512])
  if not m:
    raise BinaryReadError("not a tagged text-header container")
  body = data.find(b".BODY", m.end())
  return TaggedContainer(
      kind=m.group(1).decode("ascii"),
      banner=m.group(2).decode("latin-1"),
      tool_line=m.group(3).decode("latin-1"),
      extra_line=m.group(4).decode("latin-1"),
      start_offset=m.end(),
      body_marker=body if body >= 0 else None,
      size=len(data))


@dataclass
class GlyphRecord:
  x: int
  y: int
  width: int
  code: int


def parse_glyph_table(data: bytes) -> Tuple[List[int], List[GlyphRecord]]:
  """Parses a plain little-endian glyph table (observed in a font.dat).

  Layout (probable, validated against one sample): four u32 header words
  followed by 16-byte records (x, y, width, charcode). Any trailing bytes
  that do not form a whole record are ignored.

  Returns:
    (header words, glyph records).
  Raises:
    BinaryReadError: if the buffer is shorter than the header.
  """
  r = BinaryReader(data)
  header = [r.u32() for _ in range(4)]
  glyphs = []
  while r.remaining >= 16:
    x, y, w, code = r.u32(), r.u32(), r.u32(), r.u32()
    glyphs.append(GlyphRecord(x, y, w, code))
  return header, glyphs
