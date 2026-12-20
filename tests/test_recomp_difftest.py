"""Unit tests for tools/recomp/difftest.py using in-memory run output."""

import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "recomp"))

import difftest  # noqa: E402

REF = "\n".join([
    "k_a i 0000000000000001 => 0000002a",
    "k_a i 0000000000000002 => 0000002b",
    "x87_fcos i 4000000000000000 => bffecd17bf7c2c5be958 4020",
    "k_dup i 0000000000000000 => 00000001",
    "k_dup i 0000000000000000 => 00000002",
    "noise that is not a record",
])


def run(cand, notes=(), stderr="", baselines=None):
  return difftest.build_report(REF, cand, "t", list(notes), 0, stderr,
                               baselines)


class DifftestTest(unittest.TestCase):

  def test_parse_numbers_duplicate_records(self):
    rows = difftest.parse_records(REF)
    self.assertEqual(len(rows), 5)
    self.assertEqual([r[4] for r in rows if r[0] == "k_dup"], [0, 1])

  def test_all_exact(self):
    rep = run(REF)
    self.assertEqual(rep["total"]["exact"], 5)
    self.assertEqual(rep["total"].get("silent-wrong", 0), 0)

  def test_unannotated_difference_is_silent_wrong(self):
    rep = run(REF.replace("0000002b", "0000002c"))
    self.assertEqual(rep["total"]["silent-wrong"], 1)

  def test_annotation_makes_it_known_not_exact(self):
    note = {"match": "k_a", "input": "0*2", "reason": "why"}
    rep = run(REF.replace("0000002b", "0000002c"), [note])
    self.assertEqual(rep["total"]["known"], 1)
    self.assertEqual(rep["total"].get("silent-wrong", 0), 0)
    # the other input of the same kernel is not excused
    rep = run(REF.replace("0000002a", "00000000"), [note])
    self.assertEqual(rep["total"]["silent-wrong"], 1)

  def test_expect_pins_the_architectural_value(self):
    note = {"match": "k_a", "input": "0*2", "reason": "reference is wrong",
            "expect": "0000002c"}
    rep = run(REF.replace("0000002b", "0000002c"), [note])
    self.assertEqual(rep["total"]["known"], 1)
    # differs from the reference and from the pinned value: not excused
    rep = run(REF.replace("0000002b", "0000002d"), [note])
    self.assertEqual(rep["total"]["silent-wrong"], 1)

  def test_x87_tolerance(self):
    note = {"match": "x87_.*", "tolerance": {"max_ulp": 1, "ignore_sw": "0020"}}
    near = REF.replace("e958 4020", "e959 4000")
    self.assertEqual(run(near, [note])["total"]["close"], 1)
    far = REF.replace("e958 4020", "e95a 4020")
    self.assertEqual(run(far, [note])["total"]["silent-wrong"], 1)
    flags = REF.replace("e958 4020", "e958 4100")
    self.assertEqual(run(flags, [note])["total"]["silent-wrong"], 1)
    expo = REF.replace("bffecd", "bfffcd")
    self.assertEqual(run(expo, [note])["total"]["silent-wrong"], 1)

  def test_truncated_run_reports_missing_and_failure_class(self):
    cand = "\n".join(REF.splitlines()[:2])
    err = "FATAL: integer divide error (#DE) at 004061EA\n"
    rep = run(cand, stderr=err)
    self.assertEqual(rep["total"]["missing"], 3)
    self.assertEqual(rep["failure"]["class"], "exception handling")

  def test_failure_classes(self):
    cases = {
        "FATAL: unimplemented instruction at 00401000: fld": "unsupported instruction",
        "FATAL: branch at 1 to 2 outside lifted code": "control-flow recovery",
        "FATAL: lifted DLL a.dll: cannot open x": "PE loading",
        "FATAL: something odd": "unclassified",
    }
    for text, cls in cases.items():
      self.assertEqual(difftest.classify_failure(text)[0], cls)
    self.assertIsNone(difftest.classify_failure("all fine"))

  def test_extra_records_fail(self):
    rep = run(REF + "\nk_new i 0000000000000009 => 00000001")
    self.assertEqual(len(rep["extra"]), 1)

  def test_markdown_and_baseline_table(self):
    base = {"Ghidra": {"k/arm64": {"verdict": "WRONG"}}}
    rep = difftest.build_report("k i 00 => 01", "k i 00 => 01", "t", [], 0, "",
                                base)
    md = difftest.render_md(rep)
    self.assertIn("| k | WRONG | exact |", md)
    self.assertIn("exact 1", md)


if __name__ == "__main__":
  unittest.main()
