"""Tests for tools/native (synthetic crash text and directories)."""

import os
import sys
import tempfile
import unittest
from unittest import mock

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "native"))

import cmr_app  # noqa: E402
import symbolicate  # noqa: E402

REPORT = "\n".join([
    "FATAL: SIGBUS",
    "  0 0x0000000100001000 0x0000000100000000 cmr-native f+16",
    "  1 0x0000000190000000 0x000000018f000000 libSystem.B.dylib g+4",
])


class SymbolicateTest(unittest.TestCase):

  def test_dwarf_path_missing(self):
    with tempfile.TemporaryDirectory() as d:
      self.assertIsNone(symbolicate.dwarf_path(d, "/x/cmr-native"))

  def test_dwarf_path_found(self):
    with tempfile.TemporaryDirectory() as d:
      dwarf = os.path.join(d, "a.dSYM/Contents/Resources/DWARF")
      os.makedirs(dwarf)
      open(os.path.join(dwarf, "a"), "w").close()
      self.assertEqual(symbolicate.dwarf_path(d, "/p/a"),
                       os.path.join(dwarf, "a"))

  def test_only_images_with_dsym_are_resolved(self):
    with tempfile.TemporaryDirectory() as d:
      dwarf = os.path.join(d, "cmr-native.dSYM/Contents/Resources/DWARF")
      os.makedirs(dwarf)
      open(os.path.join(dwarf, "cmr-native"), "w").close()
      fake = mock.Mock(returncode=0, stdout="f (in cmr-native) (app.cpp:7)\n")
      with mock.patch("subprocess.run", return_value=fake) as run:
        out = symbolicate.symbolicate(REPORT, d)
      self.assertEqual(run.call_count, 1)  # the system library is skipped
      self.assertIn("=> f (in cmr-native) (app.cpp:7)", out)
      self.assertEqual(out.count("=>"), 1)
      args = run.call_args[0][0]
      self.assertEqual(args[-2:], ["0x0000000100000000", "0x0000000100001000"])

  def test_atos_failure_keeps_the_frame(self):
    with tempfile.TemporaryDirectory() as d:
      dwarf = os.path.join(d, "cmr-native.dSYM/Contents/Resources/DWARF")
      os.makedirs(dwarf)
      open(os.path.join(dwarf, "cmr-native"), "w").close()
      fake = mock.Mock(returncode=1, stdout="")
      with mock.patch("subprocess.run", return_value=fake):
        out = symbolicate.symbolicate(REPORT, d)
      self.assertNotIn("=>", out)
      self.assertIn("FATAL: SIGBUS", out)


class AppIconTest(unittest.TestCase):

  def test_icon_source_finds_the_staged_shortcut_icon(self):
    with tempfile.TemporaryDirectory() as d:
      path = os.path.join(d, "crystalmaze.ico")
      open(path, "wb").close()
      self.assertEqual(cmr_app.icon_source(d), path)

  def test_icon_source_reports_a_missing_icon(self):
    with tempfile.TemporaryDirectory() as d:
      with self.assertRaises(SystemExit):
        cmr_app.icon_source(d)


if __name__ == "__main__":
  unittest.main()
