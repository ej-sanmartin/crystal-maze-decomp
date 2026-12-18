"""Bounds-checked little/big-endian binary reader.

Every read validates the requested range against the buffer, so malformed
input raises BinaryReadError instead of returning short or wrapped data.
"""

from __future__ import annotations

import struct
from typing import Optional


class BinaryReadError(Exception):
  """Raised when a read would leave the buffer or a field is invalid."""


class BinaryReader:
  """Sequential and random-access reader over an immutable byte buffer.

  Args:
    data: Buffer to read.
    little_endian: Byte order used by the integer helpers.
    base: Offset in `data` where this reader's view starts.
    size: Length of the view; defaults to the rest of the buffer.
  """

  def __init__(self, data: bytes, little_endian: bool = True,
               base: int = 0, size: Optional[int] = None):
    if base < 0 or base > len(data):
      raise BinaryReadError(f"base {base} outside buffer {len(data)}")
    if size is None:
      size = len(data) - base
    if size < 0 or base + size > len(data):
      raise BinaryReadError(f"view {base}+{size} outside {len(data)}")
    self._data = data
    self._base = base
    self._size = size
    self._pos = 0
    self._endian = "<" if little_endian else ">"

  @property
  def size(self) -> int:
    return self._size

  @property
  def pos(self) -> int:
    return self._pos

  @property
  def remaining(self) -> int:
    return self._size - self._pos

  def seek(self, offset: int) -> None:
    """Moves to `offset` relative to the view start (end is allowed)."""
    if offset < 0 or offset > self._size:
      raise BinaryReadError(f"seek {offset} outside view {self._size}")
    self._pos = offset

  def skip(self, count: int) -> None:
    """Advances `count` bytes, bounds checked."""
    self.seek(self._pos + count)

  def align(self, alignment: int) -> None:
    """Advances to the next multiple of `alignment` (power of two or not)."""
    if alignment <= 0:
      raise BinaryReadError("alignment must be positive")
    self.seek(-(-self._pos // alignment) * alignment)

  def _check(self, offset: int, length: int) -> int:
    if offset < 0 or length < 0 or offset + length > self._size:
      raise BinaryReadError(
          f"read {length} at {offset} outside view {self._size}")
    return self._base + offset

  def bytes_at(self, offset: int, length: int) -> bytes:
    """Returns `length` bytes at `offset` without moving the cursor."""
    start = self._check(offset, length)
    return self._data[start:start + length]

  def read(self, length: int) -> bytes:
    """Reads `length` bytes and advances the cursor."""
    out = self.bytes_at(self._pos, length)
    self._pos += length
    return out

  def _unpack(self, fmt: str, offset: Optional[int]):
    code = self._endian + fmt
    width = struct.calcsize(code)
    at = self._pos if offset is None else offset
    value = struct.unpack(code, self.bytes_at(at, width))[0]
    if offset is None:
      self._pos += width
    return value

  def u8(self, offset: Optional[int] = None) -> int:
    return self._unpack("B", offset)

  def u16(self, offset: Optional[int] = None) -> int:
    return self._unpack("H", offset)

  def u32(self, offset: Optional[int] = None) -> int:
    return self._unpack("I", offset)

  def u64(self, offset: Optional[int] = None) -> int:
    return self._unpack("Q", offset)

  def i32(self, offset: Optional[int] = None) -> int:
    return self._unpack("i", offset)

  def f32(self, offset: Optional[int] = None) -> float:
    return self._unpack("f", offset)

  def cstring(self, offset: Optional[int] = None,
              limit: int = 4096) -> str:
    """Reads a NUL-terminated Latin-1 string of at most `limit` bytes."""
    at = self._pos if offset is None else offset
    end = min(self._size, at + limit)
    raw = self.bytes_at(at, end - at)
    nul = raw.find(b"\0")
    if nul < 0:
      raise BinaryReadError(f"unterminated string at {at}")
    if offset is None:
      self._pos = at + nul + 1
    return raw[:nul].decode("latin-1")
