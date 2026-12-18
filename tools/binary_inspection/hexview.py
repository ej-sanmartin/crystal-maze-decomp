"""Hex dump, Shannon entropy, and string extraction helpers."""

from __future__ import annotations

import math
import re
from typing import Iterator, List, Tuple


def hexdump(data: bytes, start: int = 0, width: int = 16) -> str:
  """Formats `data` as offset / hex / ASCII lines.

  Args:
    data: Bytes to display.
    start: Address label of the first byte.
    width: Bytes per line.
  Returns:
    The multi-line dump, without a trailing newline.
  """
  lines = []
  for i in range(0, len(data), width):
    chunk = data[i:i + width]
    hexes = " ".join(f"{b:02x}" for b in chunk)
    text = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
    lines.append(f"{start + i:08x}  {hexes:<{width * 3 - 1}}  |{text}|")
  return "\n".join(lines)


def entropy(data: bytes) -> float:
  """Returns Shannon entropy in bits per byte (0.0 to 8.0)."""
  if not data:
    return 0.0
  counts = [0] * 256
  for b in data:
    counts[b] += 1
  total = len(data)
  return -sum(c / total * math.log2(c / total) for c in counts if c)


def entropy_blocks(data: bytes, block: int = 4096) -> List[Tuple[int, float]]:
  """Returns (offset, entropy) for each `block`-sized window."""
  if block <= 0:
    raise ValueError("block must be positive")
  return [(i, entropy(data[i:i + block])) for i in range(0, len(data), block)]


def ascii_strings(data: bytes, min_len: int = 5) -> Iterator[Tuple[int, str]]:
  """Yields (offset, text) for printable ASCII runs of >= `min_len`."""
  pattern = re.compile(rb"[\x20-\x7e]{%d,}" % min_len)
  for m in pattern.finditer(data):
    yield m.start(), m.group().decode("ascii")


def utf16_strings(data: bytes, min_len: int = 5) -> Iterator[Tuple[int, str]]:
  """Yields (offset, text) for little-endian UTF-16 ASCII-range runs."""
  pattern = re.compile(rb"(?:[\x20-\x7e]\x00){%d,}" % min_len)
  for m in pattern.finditer(data):
    yield m.start(), m.group().decode("utf-16-le")
