"""Minimal bounds-checked PE32/PE32+ header and section parser."""

from __future__ import annotations

import datetime
from dataclasses import dataclass, field
from typing import List, Optional

from binreader import BinaryReader, BinaryReadError
from hexview import entropy

DIR_NAMES = ["export", "import", "resource", "exception", "security",
             "basereloc", "debug", "architecture", "globalptr", "tls",
             "load_config", "bound_import", "iat", "delay_import",
             "clr", "reserved"]
MACHINES = {0x14c: "x86", 0x8664: "x86_64", 0x1c0: "arm", 0xaa64: "arm64"}


@dataclass
class Section:
  name: str
  virtual_size: int
  virtual_address: int
  raw_size: int
  raw_offset: int
  characteristics: int
  entropy: float = 0.0

  @property
  def flags(self) -> str:
    c = self.characteristics
    return ("R" if c & 0x40000000 else "-") + \
           ("W" if c & 0x80000000 else "-") + \
           ("X" if c & 0x20000000 else "-")


@dataclass
class PE:
  data: bytes
  machine: int = 0
  timestamp: int = 0
  characteristics: int = 0
  is_pe32_plus: bool = False
  entry_rva: int = 0
  image_base: int = 0
  section_alignment: int = 0
  file_alignment: int = 0
  size_of_image: int = 0
  subsystem: int = 0
  linker: str = ""
  os_version: str = ""
  checksum: int = 0
  e_lfanew: int = 0
  data_dirs: dict = field(default_factory=dict)
  sections: List[Section] = field(default_factory=list)

  @property
  def machine_name(self) -> str:
    return MACHINES.get(self.machine, f"0x{self.machine:x}")

  @property
  def is_dll(self) -> bool:
    return bool(self.characteristics & 0x2000)

  @property
  def utc_time(self) -> str:
    try:
      t = datetime.datetime.fromtimestamp(self.timestamp, datetime.timezone.utc)
      return t.strftime("%Y-%m-%d %H:%M:%S")
    except (OverflowError, OSError, ValueError):
      return "invalid"

  def rva_to_offset(self, rva: int) -> Optional[int]:
    """Maps an RVA to a file offset; None if unmapped or uninitialized."""
    for s in self.sections:
      span = max(s.virtual_size, s.raw_size)
      if s.virtual_address <= rva < s.virtual_address + span:
        delta = rva - s.virtual_address
        if delta >= s.raw_size:
          return None
        return s.raw_offset + delta
    if rva < self.section_alignment:  # headers
      return rva
    return None

  def section_at(self, rva: int) -> Optional[Section]:
    for s in self.sections:
      if s.virtual_address <= rva < s.virtual_address + max(
          s.virtual_size, s.raw_size):
        return s
    return None

  def reader(self) -> BinaryReader:
    return BinaryReader(self.data)


def parse_pe(data: bytes) -> PE:
  """Parses PE headers and the section table.

  Args:
    data: Complete file contents.
  Returns:
    A PE with headers, data directories, and sections populated.
  Raises:
    BinaryReadError: if the file is truncated or not a PE image.
  """
  r = BinaryReader(data)
  if r.bytes_at(0, 2) != b"MZ":
    raise BinaryReadError("missing MZ signature")
  pe = PE(data=data)
  pe.e_lfanew = r.u32(0x3c)
  if r.bytes_at(pe.e_lfanew, 4) != b"PE\0\0":
    raise BinaryReadError("missing PE signature")
  r.seek(pe.e_lfanew + 4)
  pe.machine = r.u16()
  nsec = r.u16()
  pe.timestamp = r.u32()
  r.skip(8)  # symbol table pointer and count
  opt_size = r.u16()
  pe.characteristics = r.u16()
  opt_start = r.pos
  magic = r.u16()
  if magic not in (0x10b, 0x20b):
    raise BinaryReadError(f"unknown optional header magic 0x{magic:x}")
  pe.is_pe32_plus = magic == 0x20b
  pe.linker = f"{r.u8()}.{r.u8()}"
  r.skip(12)  # code/data sizes
  pe.entry_rva = r.u32()
  r.skip(4)  # base of code
  if pe.is_pe32_plus:
    pe.image_base = r.u64()
  else:
    r.skip(4)  # base of data
    pe.image_base = r.u32()
  pe.section_alignment = r.u32()
  pe.file_alignment = r.u32()
  pe.os_version = f"{r.u16()}.{r.u16()}"
  r.skip(8)  # image and subsystem versions
  r.skip(4)  # win32 version
  pe.size_of_image = r.u32()
  r.skip(4)  # size of headers
  pe.checksum = r.u32()
  pe.subsystem = r.u16()
  r.skip(2)  # dll characteristics
  r.skip(32 if pe.is_pe32_plus else 16)  # stack/heap sizes
  r.skip(4)  # loader flags
  ndirs = min(r.u32(), 16)
  for i in range(ndirs):
    rva, size = r.u32(), r.u32()
    if rva or size:
      pe.data_dirs[DIR_NAMES[i]] = (rva, size)
  r.seek(opt_start + opt_size)
  for _ in range(nsec):
    raw_name = r.read(8)
    name = raw_name.rstrip(b"\0").decode("latin-1")
    vsize, vaddr, rsize, roff = r.u32(), r.u32(), r.u32(), r.u32()
    r.skip(12)  # relocations, line numbers
    chars = r.u32()
    sec = Section(name, vsize, vaddr, rsize, roff, chars)
    if roff + rsize <= len(data):
      sec.entropy = entropy(data[roff:roff + rsize])
    pe.sections.append(sec)
  return pe
