"""Calls individual functions of a 32-bit PE image inside a CPU emulator.

Generic ABI test harness: maps the sections of a PE at its preferred base
(no relocation, no imports, no OS), sets up a stack and a heap, applies one of
the MSVC x86 calling conventions, runs until return, and reports EAX/EDX,
the x87 top-of-stack and the contents of buffer arguments afterwards.

Only the bytes of the requested function (and whatever it calls inside the
image) execute, inside the emulator; no process is created. A call that
leaves the image or touches an import is reported as a fault, not guessed.
Requires the `unicorn` package (needs JIT memory: run outside the agent
sandbox).
"""

from __future__ import annotations

import struct
import sys
from dataclasses import dataclass, field
from fractions import Fraction
from pathlib import Path
from typing import Dict, List, Optional, Tuple

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "binary_inspection"))

from pe import parse_pe  # noqa: E402
from pe_tables import read_exports, read_import_slots  # noqa: E402

from unicorn import Uc, UcError, UC_ARCH_X86, UC_MODE_32  # noqa: E402
from unicorn import x86_const as X  # noqa: E402

# Helper regions live high, clear of any PE image base (Maze.exe is 0x400000,
# engine DLLs 0x65400000-0x67000000). TRAP_BASE is never mapped.
STACK_BASE, STACK_SIZE = 0x7E000000, 0x20000
HEAP_BASE, HEAP_SIZE = 0x7E100000, 0x20000
RET_ADDR = 0x7E200000
TEB_BASE = 0x7E300000
GDT_BASE = 0x7E400000
STUB_BASE, TRAP_BASE = 0x7E500000, 0x7F000000
MAX_INSNS = 500_000

_LOAD_ARG = bytes.fromhex("dd442404")  # fld qword [esp+4]
_ACOS_ST0 = bytes.fromhex("d9c0d8c8d9e8dee1d9fad9c9d9f3c3")
_ASIN_ST0 = bytes.fromhex("d9c0d8c8d9e8dee1d9fad9f3c3")
# msvcrt.dll math stubs as real x87 code (cdecl, double args on the stack;
# the _CI* variants take ST0).
STUBS: Dict[str, bytes] = {
    "sin": _LOAD_ARG + bytes.fromhex("d9fec3"),
    "cos": _LOAD_ARG + bytes.fromhex("d9ffc3"),
    "tan": _LOAD_ARG + bytes.fromhex("d9f2ddd8c3"),
    "atan": _LOAD_ARG + bytes.fromhex("d9e8d9f3c3"),
    "atan2": _LOAD_ARG + bytes.fromhex("dd44240cd9f3c3"),  # y, x
    "sqrt": _LOAD_ARG + bytes.fromhex("d9fac3"),
    "acos": _LOAD_ARG + _ACOS_ST0,
    "asin": _LOAD_ARG + _ASIN_ST0,
    "_CIacos": _ACOS_ST0,
    "_CIasin": _ASIN_ST0,
    "_CIsin": bytes.fromhex("d9fec3"),
    "_CIcos": bytes.fromhex("d9ffc3"),
    "_CIsqrt": bytes.fromhex("d9fac3"),
    "_ftol": bytes.fromhex(
        "83ec0cd97c2408" "0fb7442408" "80cc0c" "6689442404" "d96c2404"
        "df7c2400" "d96c2408" "8b0424" "8b542404" "83c40c" "c3"),
}


@dataclass
class Arg:
  """One call argument. kind: 'i' (32-bit int/pointer), 'f' (float32),
  'd' (float64), 'q' (int64) or 'buf' (pointer to a bytes buffer)."""
  kind: str
  value: object


@dataclass
class Result:
  eax: int = 0
  edx: int = 0
  st0: Optional[float] = None
  bufs: List[bytes] = field(default_factory=list)
  fault: str = ""
  insns: int = 0


def _fp_value(mant: int, expo: int) -> float:
  sign = -1 if expo & 0x8000 else 1
  e = expo & 0x7FFF
  if mant == 0:
    return 0.0 * sign
  return sign * float(Fraction(mant, 1 << 63) * Fraction(2) ** (e - 16383))


class PeEmu:
  """A loaded PE32 image that can execute function calls."""

  def __init__(self, path: str):
    self.data = Path(path).read_bytes()
    self.pe = parse_pe(self.data)
    self.exports: Dict[str, int] = {n: r for _, n, r in read_exports(self.pe)}
    self.base = self.pe.image_base
    self.uc = Uc(UC_ARCH_X86, UC_MODE_32)
    size = (self.pe.size_of_image + 0xFFF) & ~0xFFF
    if not (self.base + size <= STACK_BASE or self.base >= TRAP_BASE):
      raise ValueError(f"image {self.base:#x}+{size:#x} overlaps helpers")
    self.uc.mem_map(self.base, size)
    self.uc.mem_write(self.base, self.data[:0x400])  # PE headers
    for s in self.pe.sections:
      raw = self.data[s.raw_offset:s.raw_offset + s.raw_size]
      n = s.virtual_size or len(raw)
      self.uc.mem_write(self.base + s.virtual_address, raw[:n])
    self.uc.mem_map(STACK_BASE, STACK_SIZE)
    self.uc.mem_map(HEAP_BASE, HEAP_SIZE)
    self.uc.mem_map(TEB_BASE, 0x1000)  # minimal TEB; fs:[0] = SEH chain head
    self.uc.mem_write(TEB_BASE, struct.pack("<I", 0xFFFFFFFF))
    self._install_fs_segment()
    self.uc.mem_map(RET_ADDR, 0x1000)
    self.uc.mem_write(RET_ADDR, b"\xf4")  # hlt: marks "returned"
    self.image_end = self.base + size
    self.trap_names: Dict[int, str] = {}
    self._bind_imports()

  @staticmethod
  def _descriptor(base: int, limit: int, access: int, flags: int) -> bytes:
    d = limit & 0xFFFF
    d |= (base & 0xFFFFFF) << 16
    d |= access << 40
    d |= ((limit >> 16) & 0xF) << 48
    d |= flags << 52
    d |= ((base >> 24) & 0xFF) << 56
    return struct.pack("<Q", d)

  def _install_fs_segment(self) -> None:
    """Flat GDT (CS/DS/ES/SS) plus an FS descriptor based on the TEB."""
    self.uc.mem_map(GDT_BASE, 0x1000)
    d = self._descriptor
    self.uc.mem_write(GDT_BASE + 8 * 1, d(0, 0xFFFFF, 0x9A, 0xC))  # code, DPL0
    self.uc.mem_write(GDT_BASE + 8 * 2, d(0, 0xFFFFF, 0x92, 0xC))  # data, DPL0
    self.uc.mem_write(GDT_BASE + 8 * 15, d(TEB_BASE, 0xFFF, 0x92, 0x4))
    self.uc.reg_write(X.UC_X86_REG_GDTR, (0, GDT_BASE, 8 * 16 - 1, 0))
    for reg in (X.UC_X86_REG_DS, X.UC_X86_REG_ES, X.UC_X86_REG_SS):
      self.uc.reg_write(reg, 2 << 3)
    self.uc.reg_write(X.UC_X86_REG_CS, 1 << 3)
    self.uc.reg_write(X.UC_X86_REG_FS, 15 << 3)

  def _bind_imports(self) -> None:
    """Points each IAT slot at a code stub, or at a unique trap address."""
    self.uc.mem_map(STUB_BASE, 0x10000)
    used = 0
    for i, (dll, name, slot) in enumerate(read_import_slots(self.pe)):
      if dll == "msvcrt.dll" and name in STUBS:
        target = STUB_BASE + 64 * used
        used += 1
        self.uc.mem_write(target, STUBS[name])
      else:
        target = TRAP_BASE + 16 * i
        self.trap_names[target] = f"{dll}!{name}"
      self.uc.mem_write(self.base + slot, struct.pack("<I", target))

  def addr(self, export: str) -> int:
    return self.base + self.exports[export]

  def call(self, addr: int, convention: str, args: List[Arg],
           ret: str = "i") -> Result:
    """Runs `addr` once. convention: cdecl|stdcall|fastcall|thiscall."""
    uc = self.uc
    uc.mem_write(HEAP_BASE, bytes(HEAP_SIZE))
    heap, ptrs, bufs = HEAP_BASE, [], []
    words: List[int] = []  # stack words in argument order
    regs: List[int] = []
    reg_slots = {"fastcall": 2, "thiscall": 1}.get(convention, 0)
    for a in args:
      if a.kind == "buf":
        data = bytes(a.value)  # type: ignore[arg-type]
        uc.mem_write(heap, data)
        ptrs.append((heap, len(data)))
        word = [heap]
        heap += (len(data) + 15) & ~15
      elif a.kind == "i":
        word = [int(a.value) & 0xFFFFFFFF]  # type: ignore[arg-type]
      elif a.kind == "f":
        word = [struct.unpack("<I", struct.pack("<f", a.value))[0]]
      elif a.kind == "d":
        lo, hi = struct.unpack("<II", struct.pack("<d", a.value))
        word = [lo, hi]
      elif a.kind == "q":
        v = int(a.value) & 0xFFFFFFFFFFFFFFFF  # type: ignore[arg-type]
        word = [v & 0xFFFFFFFF, v >> 32]
      else:
        raise ValueError(a.kind)
      if len(regs) < reg_slots and a.kind in ("i", "buf"):
        regs.append(word[0])
      else:
        words.extend(word)
    sp = STACK_BASE + STACK_SIZE - 0x100
    sp -= 4 * len(words)
    uc.mem_write(sp, b"".join(struct.pack("<I", w) for w in words))
    sp -= 4
    uc.mem_write(sp, struct.pack("<I", RET_ADDR))
    for reg in (X.UC_X86_REG_EAX, X.UC_X86_REG_EBX, X.UC_X86_REG_ESI,
                X.UC_X86_REG_EDI, X.UC_X86_REG_EBP, X.UC_X86_REG_EDX,
                X.UC_X86_REG_ECX):
      uc.reg_write(reg, 0)
    uc.reg_write(X.UC_X86_REG_ESP, sp)
    for r, v in zip((X.UC_X86_REG_ECX, X.UC_X86_REG_EDX), regs):
      uc.reg_write(r, v)
    uc.reg_write(X.UC_X86_REG_EFLAGS, 0x202)
    uc.reg_write(X.UC_X86_REG_FPCW, 0x27F)  # MSVC default: 53-bit precision
    res = Result()
    try:
      uc.emu_start(addr, RET_ADDR, count=MAX_INSNS)
    except UcError as exc:
      eip = uc.reg_read(X.UC_X86_REG_EIP)
      res.fault = f"{exc} at eip={eip:#010x}"
      if eip in self.trap_names:
        res.fault = f"unhooked import {self.trap_names[eip]}"
    res.eax = uc.reg_read(X.UC_X86_REG_EAX)
    res.edx = uc.reg_read(X.UC_X86_REG_EDX)
    if ret in ("f", "d") and not res.fault:
      top = (uc.reg_read(X.UC_X86_REG_FPSW) >> 11) & 7
      mant, expo = uc.reg_read(X.UC_X86_REG_FP0 + top)
      res.st0 = _fp_value(mant, expo)
    res.bufs = [bytes(uc.mem_read(p, n)) for p, n in ptrs]
    return res


def float_bits(x: float) -> int:
  return struct.unpack("<I", struct.pack("<f", x))[0]


def double_bits(x: float) -> int:
  return struct.unpack("<Q", struct.pack("<d", x))[0]
