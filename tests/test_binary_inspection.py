"""Unit tests for tools/binary_inspection using synthetic fixtures only."""

import os
import struct
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "binary_inspection"))
sys.path.insert(0, os.path.join(ROOT, "tests", "fixtures"))

import synthetic  # noqa: E402
from binreader import BinaryReadError, BinaryReader  # noqa: E402
from containers import inspect_tagged_container, parse_glyph_table  # noqa: E402,E501
from hexview import (ascii_strings, entropy, entropy_blocks,  # noqa: E402
                     hexdump, utf16_strings)
from magic import packer_hints, sniff  # noqa: E402
from pe import parse_pe  # noqa: E402
from pe_tables import read_exports, read_imports  # noqa: E402


class BinaryReaderTest(unittest.TestCase):

  def test_integers_little_and_big(self):
    data = bytes([1, 2, 3, 4, 5, 6, 7, 8])
    self.assertEqual(BinaryReader(data).u32(), 0x04030201)
    self.assertEqual(BinaryReader(data, little_endian=False).u32(),
                     0x01020304)
    self.assertEqual(BinaryReader(data).u64(), 0x0807060504030201)

  def test_out_of_bounds_raises(self):
    r = BinaryReader(b"\x00\x01")
    with self.assertRaises(BinaryReadError):
      r.u32()
    with self.assertRaises(BinaryReadError):
      r.bytes_at(1, 2)
    with self.assertRaises(BinaryReadError):
      r.seek(3)
    self.assertEqual(r.pos, 0)

  def test_negative_and_huge_lengths_rejected(self):
    r = BinaryReader(b"abcd")
    with self.assertRaises(BinaryReadError):
      r.bytes_at(-1, 2)
    with self.assertRaises(BinaryReadError):
      r.bytes_at(0, 2 ** 40)

  def test_view_is_relative(self):
    r = BinaryReader(b"xxxx\x07\x00yy", base=4, size=2)
    self.assertEqual(r.u16(), 7)
    with self.assertRaises(BinaryReadError):
      r.u8()

  def test_cstring_and_alignment(self):
    r = BinaryReader(b"hi\0there")
    self.assertEqual(r.cstring(), "hi")
    self.assertEqual(r.pos, 3)
    r.align(4)
    self.assertEqual(r.pos, 4)
    with self.assertRaises(BinaryReadError):
      r.cstring()  # unterminated

  def test_float(self):
    self.assertAlmostEqual(BinaryReader(struct.pack("<f", 1.5)).f32(), 1.5)


class HexViewTest(unittest.TestCase):

  def test_hexdump_format(self):
    line = hexdump(b"AB\x00", start=0x10)
    self.assertTrue(line.startswith("00000010  41 42 00"))
    self.assertTrue(line.endswith("|AB.|"))

  def test_entropy_bounds(self):
    self.assertEqual(entropy(b""), 0.0)
    self.assertEqual(entropy(b"\x00" * 100), 0.0)
    self.assertAlmostEqual(entropy(bytes(range(256))), 8.0)

  def test_entropy_blocks(self):
    blocks = entropy_blocks(b"\x00" * 8 + bytes(range(8)), 8)
    self.assertEqual([o for o, _ in blocks], [0, 8])
    self.assertLess(blocks[0][1], blocks[1][1])

  def test_strings(self):
    data = b"\x00hello world\x01ab\x00wide".replace(b"wide", b"")
    self.assertEqual(list(ascii_strings(data, 5)), [(1, "hello world")])
    wide = "title".encode("utf-16-le")
    self.assertEqual(list(utf16_strings(b"\x01" + wide, 5)), [(1, "title")])


class PeTest(unittest.TestCase):

  def test_parse_headers_and_sections(self):
    pe = parse_pe(synthetic.build_pe32())
    self.assertEqual(pe.machine_name, "x86")
    self.assertFalse(pe.is_pe32_plus)
    self.assertEqual(pe.image_base, 0x400000)
    self.assertEqual([s.name for s in pe.sections], [".text"])
    self.assertEqual(pe.sections[0].flags, "R-X")

  def test_imports_and_exports_round_trip(self):
    blob = synthetic.build_pe32(
        imports={"kernel32.dll": ["ExitProcess", "Sleep"],
                 "user32.dll": ["MessageBoxA"]},
        exports=[("Alpha", 0x100), ("Beta", 0x120)])
    pe = parse_pe(blob)
    self.assertEqual(read_imports(pe), {
        "kernel32.dll": ["ExitProcess", "Sleep"],
        "user32.dll": ["MessageBoxA"]})
    self.assertEqual([(n, r) for _, n, r in read_exports(pe)],
                     [("Alpha", 0x1100), ("Beta", 0x1120)])
    self.assertTrue(pe.is_dll)

  def test_rva_mapping(self):
    pe = parse_pe(synthetic.build_pe32())
    self.assertEqual(pe.rva_to_offset(0x1010), 0x210)
    self.assertIsNone(pe.rva_to_offset(0x9000))

  def test_rejects_garbage(self):
    for bad in (b"", b"MZ", b"ZM" + b"\0" * 100,
                b"MZ" + b"\0" * 0x3a + struct.pack("<I", 0x7fffffff)):
      with self.assertRaises(BinaryReadError):
        parse_pe(bad)

  def test_truncated_section_table_rejected(self):
    blob = synthetic.build_pe32()
    with self.assertRaises(BinaryReadError):
      parse_pe(blob[:0x150])

  def test_packer_hint_for_upx_names(self):
    pe = parse_pe(synthetic.build_pe32(section_name=b"UPX1"))
    self.assertTrue(any("UPX" in h for h in packer_hints(pe)))
    self.assertEqual(packer_hints(parse_pe(synthetic.build_pe32())), [])


class MagicAndContainersTest(unittest.TestCase):

  def test_sniff(self):
    self.assertEqual(sniff(b"\x89PNG\r\n\x1a\n"), "png")
    self.assertEqual(sniff(b"RIFF\0\0\0\0WAVEfmt "), "wav")
    self.assertEqual(sniff(b"OggS\0"), "ogg")
    self.assertEqual(sniff(b"\xde\xad\xbe\xef"), "unknown")
    self.assertEqual(sniff(b"plain text\n"), "text")

  def test_tagged_container(self):
    info = inspect_tagged_container(
        synthetic.build_tagged_container("cab", b"xyz"))
    self.assertEqual(info.kind, "cab")
    self.assertEqual(info.banner, "Synthetic Test Container")
    self.assertEqual(info.body_marker, info.start_offset + 8)

  def test_tagged_container_extra_header_line(self):
    info = inspect_tagged_container(
        synthetic.build_tagged_container("txt", b"z", extra="Extra Tool"))
    self.assertEqual(info.extra_line, "Extra Tool")
    self.assertEqual(info.kind, "txt")
    self.assertIsNotNone(info.body_marker)

  def test_tagged_container_rejects_other_data(self):
    with self.assertRaises(BinaryReadError):
      inspect_tagged_container(b"RIFF" + b"\0" * 64)

  def test_glyph_table(self):
    blob = synthetic.build_glyph_table([(0, 0, 17, 33), (17, 0, 12, 35)])
    header, glyphs = parse_glyph_table(blob + b"\x01\x02\x03")  # junk tail
    self.assertEqual(header, [40, 50, 50, 32])
    self.assertEqual([(g.x, g.width, g.code) for g in glyphs],
                     [(0, 17, 33), (17, 12, 35)])
    with self.assertRaises(BinaryReadError):
      parse_glyph_table(b"\x00" * 8)


if __name__ == "__main__":
  unittest.main()
