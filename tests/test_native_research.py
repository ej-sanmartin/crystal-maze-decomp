"""Unit tests for the native-feasibility tools (synthetic data only)."""

import os
import struct
import subprocess
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
for sub in ("tools/binary_inspection", "tools/analysis", "tests/fixtures"):
  sys.path.insert(0, os.path.join(ROOT, sub))

import g3d_headers  # noqa: E402
import synthetic  # noqa: E402
from msvc_names import decode, signature_text  # noqa: E402
from pe import parse_pe  # noqa: E402
from pe_tables import read_import_slots, read_imports  # noqa: E402


class MsvcNamesTest(unittest.TestCase):

  def test_fastcall_c_export(self):
    d = decode("@geVec3d_Set@16")
    self.assertEqual((d.kind, d.convention, d.name, d.arg_bytes),
                     ("c-fastcall", "fastcall", "geVec3d_Set", 16))

  def test_stdcall_and_cdecl(self):
    self.assertEqual(decode("_f@8").convention, "stdcall")
    self.assertEqual(decode("_plain").convention, "cdecl")

  def test_member_name_is_scope_first(self):
    # Regression: `?Foo@Bar@@...` is Bar::Foo, not Foo::Bar.
    d = decode("?Foo@Bar@@QAEXH@Z")
    self.assertTrue(d.ok)
    self.assertEqual(d.name, "Bar::Foo")
    self.assertEqual(d.convention, "thiscall")
    self.assertEqual(signature_text(d), "void thiscall Bar::Foo(int)")

  def test_nested_scope_and_constructor(self):
    d = decode("??0Inter@Collision@@QAE@M@Z")
    self.assertEqual(d.name, "Collision::Inter::Inter")
    self.assertEqual(d.arg_bytes, 4)

  def test_vftable_and_unsupported(self):
    d = decode("??_7geObject@@6B@")
    self.assertEqual((d.kind, d.name, d.ok), ("vftable", "geObject", True))
    self.assertFalse(decode("??_Ogarbage").ok)


class G3dHeadersTest(unittest.TestCase):
  HEADER = """
  typedef struct { float X, Y, Z; } geVec3d;
  /* GENESISAPI void GENESISCC commented_out(void); */
  GENESISAPI void GENESISCC geVec3d_Set(geVec3d *V, float X, float Y, float Z);
  GENESISAPI float GENESISCC geVec3d_Length(const geVec3d *V);
  GENESISAPI int geLog_Printf(const char *Fmt, ...);
  """

  def parse(self):
    td = g3d_headers.collect_typedefs(self.HEADER)
    return {p.name: p for p in g3d_headers.parse_text(self.HEADER, "X.h", td)}

  def test_finds_prototypes_and_skips_comments(self):
    protos = self.parse()
    self.assertEqual(sorted(protos), ["geLog_Printf", "geVec3d_Length",
                                      "geVec3d_Set"])

  def test_argument_bytes(self):
    protos = self.parse()
    self.assertEqual(protos["geVec3d_Set"].arg_bytes, 16)
    self.assertEqual(protos["geVec3d_Length"].arg_bytes, 4)

  def test_return_type(self):
    self.assertEqual(self.parse()["geVec3d_Length"].ret, "float")


class ImportSlotsTest(unittest.TestCase):

  def test_slots_match_import_names(self):
    data = synthetic.build_pe32(imports={"a.dll": ["f1", "f2"],
                                         "b.dll": ["g1"]})
    pe = parse_pe(data)
    slots = read_import_slots(pe)
    self.assertEqual([(d, n) for d, n, _ in slots],
                     [("a.dll", "f1"), ("a.dll", "f2"), ("b.dll", "g1")])
    self.assertEqual(slots[1][2] - slots[0][2], 4)  # consecutive IAT slots
    self.assertEqual(read_imports(pe), {"a.dll": ["f1", "f2"],
                                        "b.dll": ["g1"]})


def _unicorn_usable() -> bool:
  """Probes Unicorn in a subprocess (JIT memory is denied in the sandbox)."""
  code = ("from unicorn import Uc, UC_ARCH_X86, UC_MODE_32\n"
          "u = Uc(UC_ARCH_X86, UC_MODE_32); u.mem_map(0x1000, 0x1000)\n"
          "u.mem_write(0x1000, b'\\x90\\xf4'); u.emu_start(0x1000, 0x1001)\n")
  try:
    return subprocess.run([sys.executable, "-c", code],
                          capture_output=True, timeout=30).returncode == 0
  except (OSError, subprocess.TimeoutExpired):
    return False


@unittest.skipUnless(_unicorn_usable(), "unicorn unavailable or sandboxed")
class PeCallEmuTest(unittest.TestCase):
  """Executes hand-assembled bytes in a synthetic PE (original, tiny)."""

  @classmethod
  def setUpClass(cls):
    import tempfile
    # .text starts at file offset 0x200; build_pe32 reserves 0x10 code bytes.
    img = bytearray(synthetic.build_pe32(
        exports=[("@add@8", 0), ("_sum2", 4)]))
    img[0x200:0x204] = bytes.fromhex("8d0411c3")          # lea eax,[ecx+edx]
    img[0x204:0x20d] = bytes.fromhex("8b44240403442408c3")  # cdecl a+b
    cls.tmp = tempfile.NamedTemporaryFile(suffix=".dll", delete=False)
    cls.tmp.write(img)
    cls.tmp.close()
    import pe_call_emu
    cls.m = pe_call_emu
    cls.emu = pe_call_emu.PeEmu(cls.tmp.name)

  @classmethod
  def tearDownClass(cls):
    os.unlink(cls.tmp.name)

  def test_fastcall_uses_registers(self):
    r = self.emu.call(self.emu.addr("@add@8"), "fastcall",
                      [self.m.Arg("i", 3), self.m.Arg("i", 4)])
    self.assertEqual((r.eax, r.fault), (7, ""))

  def test_cdecl_uses_stack(self):
    r = self.emu.call(self.emu.addr("_sum2"), "cdecl",
                      [self.m.Arg("i", 40), self.m.Arg("i", 2)])
    self.assertEqual((r.eax, r.fault), (42, ""))

  def test_buffer_arguments_are_returned(self):
    r = self.emu.call(self.emu.addr("@add@8"), "fastcall",
                      [self.m.Arg("i", 1), self.m.Arg("buf", b"\x05\x00")])
    self.assertEqual(len(r.bufs), 1)

  def test_fp_value_decoding(self):
    self.assertEqual(self.m._fp_value(1 << 63, 0x3FFF), 1.0)
    self.assertEqual(self.m._fp_value(1 << 63, 0xC000), -2.0)
    self.assertEqual(self.m._fp_value(0, 0), 0.0)
    self.assertEqual(struct.pack("<f", self.m._fp_value(3 << 62, 0x3FFF)),
                     struct.pack("<f", 1.5))


class TypelibReportTest(unittest.TestCase):

  def test_guid_bytes_com_layout(self):
    import typelib_report
    self.assertEqual(
        typelib_report.guid_bytes("{00000001-0000-0000-C000-000000000046}"),
        bytes.fromhex("01000000" "0000" "0000" "c000" "000000000046"))

  def test_load_types_skips_null_guids(self):
    import tempfile
    import typelib_report
    rows = ("TYPE\tE\t{00000000-0000-0000-0000-000000000000}\tenum\n"
            "TYPE\tIX\t{00000001-0000-0000-C000-000000000046}\tdispatch\n")
    with tempfile.NamedTemporaryFile("w", suffix=".tsv") as f:
      f.write(rows)
      f.flush()
      self.assertEqual(typelib_report.load_types(f.name),
                       [("IX", "{00000001-0000-0000-C000-000000000046}",
                         "dispatch")])


class WineFileTraceTest(unittest.TestCase):
  GAME = "Z:\\\\x\\\\run\\\\game\\\\"

  def test_reads_attributed_by_handle_and_failed_open(self):
    import wine_file_trace
    g = self.GAME
    lines = [
        f'00c8:trace:file:CreateFileW L"{g}media\\\\a.wpg" GENERIC_READ x\n',
        "00c8:trace:file:CreateFileW returning 0000019C\n",
        "00c8:trace:file:ReadFile 0000019C 0265FB00 4096 0012F01C 0\n",
        "00c8:trace:file:NtReadFile = SUCCESS (812)\n",
        f'00c8:trace:file:CreateFileW L"{g}scripts\\\\nope.dat" GENERIC_READ x\n',
        "00c8:trace:file:CreateFileW returning FFFFFFFF\n",
        'trace:file:CreateFileW L"Z:\\\\other\\\\b.wpg" X\n',
    ]
    s = wine_file_trace.summarize(lines)
    self.assertEqual(s["opened_in_order"], ["media\\a.wpg"])
    self.assertEqual(s["failed_opens"], ["scripts\\nope.dat"])
    self.assertEqual(s["by_extension"]["wpg"],
                     {"files": 1, "reads": 1, "bytes": 812})


if __name__ == "__main__":
  unittest.main()
