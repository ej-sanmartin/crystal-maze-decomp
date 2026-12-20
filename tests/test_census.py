"""Unit tests for the compatibility census tools (synthetic inputs only)."""

import os
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "recomp"))
sys.path.insert(0, os.path.join(ROOT, "tools", "binary_inspection"))
sys.path.insert(0, os.path.join(ROOT, "tests", "fixtures"))

import census_observed  # noqa: E402
import census_priority  # noqa: E402
import hle_registry  # noqa: E402
import synthetic  # noqa: E402

SRC = r'''
// Constant return: a stub.
HLE64("kernel32.dll", GetVersion, 0) { return 0x0A; }
HLE("user32.dll", MessageBeep, 1) { return 1; }
HLE("kernel32.dll", CloseHandle, 1) {
  Handle* h = Lookup(Arg(c, 0));
  if (!h) return 0;
  h->Close();
  return 1;
}
HLE_NAMED("ddraw.dll", "IDirectDraw7::SetDisplayMode", DD_Set, 6) {
  WarnF("unsupported mode\n");
  return 0;
}
static Exports kDecl{"ddraw.dll", {"IDirectDraw7::Compact"}};
'''


class HleRegistry(unittest.TestCase):

  def scan(self, text):
    with tempfile.TemporaryDirectory() as d:
      with open(os.path.join(d, "a.cpp"), "w") as f:
        f.write(text)
      return hle_registry.scan(d)

  def test_classification(self):
    reg = self.scan(SRC)
    self.assertEqual(reg[("kernel32.dll", "GetVersion")]["status"], "stub")
    self.assertEqual(reg[("user32.dll", "MessageBeep")]["status"], "stub")
    self.assertEqual(reg[("kernel32.dll", "CloseHandle")]["status"],
                     "implemented")
    self.assertEqual(
        reg[("ddraw.dll", "IDirectDraw7::SetDisplayMode")]["status"], "partial")
    self.assertEqual(reg[("ddraw.dll", "IDirectDraw7::Compact")]["status"],
                     "declared")


class Observed(unittest.TestCase):

  def test_name_mapping(self):
    f = census_observed.hle_name
    self.assertEqual(f("ddraw", "d3d_device7_SetTransform"),
                     ("ddraw.dll", "IDirect3DDevice7::SetTransform"))
    self.assertEqual(f("ddraw", "ddraw_surface1_Blt"),
                     ("ddraw.dll", "IDirectDrawSurface::Blt"))
    self.assertEqual(f("dsound", "IDirectSoundBufferImpl_Lock"),
                     ("dsound.dll", "IDirectSoundBuffer8::Lock"))
    self.assertIsNone(f("ddraw", "DDRAW_dump_members"))


def census(loads, imports, scene=1000):
  return {"observed": {"loads": loads, "first_beginscene_line": scene},
          "modules": {"Maze.exe": {"dynamic": {"api_names_in_strings": []}},
                      "a.dll": {"dynamic": {"api_names_in_strings": ["Zed"]}}},
          "imports": imports}


def imp(module, name, status="none-name-missing", observed=None, dll="x.dll"):
  return {"module": module, "dll": dll, "name": name, "status": status,
          "category": "other", "call_sites": 1, "observed": observed}


class Priority(unittest.TestCase):

  def test_priorities(self):
    loads = [["maze.exe", 10], ["early.dll", 20], ["ddraw.dll", 100],
             ["late.dll", 200]]
    c = census(loads, [
        imp("Maze.exe", "A"),
        imp("early.dll", "B"),
        imp("late.dll", "C"),
        imp("never.dll", "D"),
        imp("late.dll", "E", observed={"count": 3, "first_line": 2000}),
        imp("late.dll", "F", status="implemented"),
    ])
    c["modules"].update({m: c["modules"]["a.dll"] for m in ()})
    gaps = {g["name"]: g for g in census_priority.classify(c, {})}
    self.assertEqual(gaps["A"]["priority"], "P0")
    self.assertEqual(gaps["B"]["priority"], "P0")
    self.assertEqual(gaps["C"]["priority"], "P1")
    self.assertEqual(gaps["D"]["priority"], "P4")
    self.assertEqual(gaps["E"]["priority"], "P1")  # loaded after ddraw: P1
    self.assertNotIn("F", gaps)
    self.assertEqual(gaps["Zed"]["priority"], "P3")

  def test_cap_and_observed_after_scene(self):
    c = census([["ddraw.dll", 100], ["late.dll", 200]],
               [imp("late.dll", "C",
                    observed={"count": 1, "first_line": 2000})])
    g = census_priority.classify(c, {"late.dll": {"priority_cap": "P3"}})
    self.assertEqual(g[0]["priority"], "P2")  # observed during normal play
    self.assertEqual(g[0]["observed_evidence"]["count"], 1)

  def test_stub_not_counted_as_supported(self):
    c = census([["ddraw.dll", 100]], [imp("Maze.exe", "S", status="stub")])
    ranks = census_priority.rank_dlls(census_priority.classify(c, {}))
    self.assertEqual(ranks, [])  # a stub is a gap but not a missing name


class PeTables(unittest.TestCase):

  def test_exports_and_ordinal_import_names(self):
    import census_pe
    from pe import parse_pe
    data = synthetic.build_pe32(imports={"k.dll": ["F"]},
                                exports=[("Foo", 0x10)])
    pe = parse_pe(data)
    ex = census_pe.read_exports_full(pe)
    self.assertEqual([(e["name"], e["forward"]) for e in ex], [("Foo", None)])
    self.assertEqual(census_pe.read_delay_imports(pe), [])


if __name__ == "__main__":
  unittest.main()
