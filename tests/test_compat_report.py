"""Tests for tools/recomp/compat_report.py (synthetic report data)."""

import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "recomp"))

import compat_report  # noqa: E402


def report(exact, wrong, gaps):
  return {
      "generated": "t",
      "translation": {"suites": {"s": {"records": exact + wrong, "exact": exact,
                                  "close": 0, "known": 0, "silent-wrong": wrong,
                                  "missing": 0, "extra": 0}},
                      "windows": "not run", "discrepancies": []},
      "runtime_api": {"hle_entries": {"implemented": 10, "stub": 2},
                      "hle_dlls": 3, "game_imports_verified_by_fixture": 1},
      "application": {"modules": {}, "distinct_imports_by_status": {},
                      "gaps_by_priority_and_status": {}, "unmodelled_dlls": [],
                      "top_dlls": []},
      "gap_keys": gaps,
  }


class CompatReport(unittest.TestCase):

  def test_flatten_ignores_non_numeric(self):
    out = {}
    compat_report.flatten("a", {"b": 1, "c": {"d": 2.5}, "e": "x",
                                "f": True, "g": [1]}, out)
    self.assertEqual(out, {"a.b": 1, "a.c.d": 2.5})

  def test_changes_report_deltas_and_gap_sets(self):
    base = report(5, 1, ["P0|k!A|stub", "P0|k!B|stub"])
    cur = report(6, 0, ["P0|k!B|stub", "P1|k!C|stub"])
    c = compat_report.changes(cur, base)
    self.assertEqual(c["metric_deltas"]["translation.suites.s.exact"], [5, 6])
    self.assertEqual(c["metric_deltas"]["translation.suites.s.silent-wrong"],
                     [1, 0])
    self.assertNotIn("runtime_api.hle_entries.stub", c["metric_deltas"])
    self.assertEqual(c["gaps_resolved_or_changed"], ["P0|k!A|stub"])
    self.assertEqual(c["gaps_new_or_changed"], ["P1|k!C|stub"])

  def test_gap_keys_distinguish_status(self):
    prio = {"gaps": [{"priority": "P0", "dll": "d", "name": "n",
                      "status": "stub"}]}
    self.assertEqual(compat_report.gap_keys(prio), ["P0|d!n|stub"])

  def test_no_overall_percentage_in_markdown(self):
    md = compat_report.render(report(5, 0, []))
    self.assertNotIn("%", md)
    self.assertIn("No baseline yet", md)


if __name__ == "__main__":
  unittest.main()
