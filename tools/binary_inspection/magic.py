"""Header signature sniffing and packer/compiler heuristics."""

from __future__ import annotations

from typing import Dict, List

from hexview import ascii_strings
from pe import PE

SIGNATURES = [
    (b"MZ", "dos/pe executable"),
    (b"\x89PNG\r\n\x1a\n", "png"),
    (b"\xff\xd8\xff", "jpeg"),
    (b"GIF87a", "gif"),
    (b"GIF89a", "gif"),
    (b"RIFF", "riff container"),
    (b"OggS", "ogg"),
    (b"PK\x03\x04", "zip"),
    (b"\x00\x00\x01\x00", "ico"),
    (b"BM", "bmp"),
    (b"DDS ", "dds"),
    (b"<?xml", "xml text"),
    (b"\x1f\x8b", "gzip"),
    (b"BZh", "bzip2"),
    (b"\xfd7zXZ", "xz"),
    (b"7z\xbc\xaf", "7z"),
    (b"Rar!", "rar"),
]


def sniff(head: bytes) -> str:
  """Returns a coarse format label for the first bytes of a file.

  Args:
    head: At least the first 16 bytes of the file (fewer is fine).
  Returns:
    A short label, 'text' for printable data, or 'unknown'.
  """
  for sig, label in SIGNATURES:
    if head.startswith(sig):
      if label == "riff container" and head[8:12] == b"WAVE":
        return "wav"
      return label
  if head and all(32 <= b < 127 or b in (9, 10, 13) for b in head):
    return "text"
  return "unknown"


def packer_hints(pe: PE) -> List[str]:
  """Lists evidence of executable packing/compression.

  Uses section names, raw-vs-virtual size mismatches, entropy, and
  well-known packer marker strings. Each hint is evidence, not proof.
  """
  hints = []
  names = [s.name for s in pe.sections]
  known = {"UPX0": "UPX", "UPX1": "UPX", ".aspack": "ASPack",
           ".petite": "Petite", ".nsp0": "NsPack", ".themida": "Themida",
           ".vmp0": "VMProtect", ".enigma1": "Enigma"}
  for n in names:
    if n in known:
      hints.append(f"section name {n!r} -> {known[n]}")
  for s in pe.sections:
    if s.raw_size == 0 and s.virtual_size > 0x1000 and "X" in s.flags:
      hints.append(f"{s.name}: executable, raw size 0, virtual "
                   f"0x{s.virtual_size:x} (unpack target)")
    if s.entropy > 7.2 and s.raw_size > 0x400:
      hints.append(f"{s.name}: high entropy {s.entropy:.2f}")
  for off, text in ascii_strings(pe.data, 4):
    if text.startswith("UPX!") or "$Info: This file is packed with the UPX" \
        in text:
      hints.append(f"UPX marker string at 0x{off:x}: {text[:48]!r}")
      break
  return hints


def compiler_hints(pe: PE, rich: List[tuple]) -> Dict[str, str]:
  """Summarizes compiler/linker evidence available from headers."""
  out = {"linker_version": pe.linker}
  if rich:
    ids = sorted({(p, b) for p, b, _ in rich})
    out["rich_header_tools"] = ", ".join(f"id{p}:build{b}" for p, b in ids)
  return out
