"""Tests for the Windows validation workflow (no Windows needed)."""

import json
import os
import subprocess
import sys
import tempfile
import unittest
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "recomp"))

import windows_compare  # noqa: E402

VALIDATE = os.path.join(ROOT, "tools", "recomp", "windows",
                        "validate_windows.py")
FAKE_EXE = 'import sys\nprint("k_a i 01 => 02")\nprint("noise")\n' \
           'print("k_b i 03 => 04\\r")\nsys.exit(int(sys.argv[1]))\n'


def make_bundle(root, exit_code):
  sdir = os.path.join(root, "s")
  os.makedirs(sdir)
  with open(os.path.join(sdir, "fake.py"), "w") as f:
    f.write(FAKE_EXE)
  manifest = {"created": "t", "suites": {"s": {
      "dir": "s", "exe": "fake.py", "args": [str(exit_code)], "sha256": {}}}}
  with open(os.path.join(root, "manifest.json"), "w") as f:
    json.dump(manifest, f)


class WindowsValidation(unittest.TestCase):

  def run_validate(self, exit_code):
    tmp = tempfile.mkdtemp()
    make_bundle(tmp, exit_code)
    out = os.path.join(tmp, "results")
    r = subprocess.run([sys.executable, VALIDATE, "--bundle", tmp, "--out", out,
                        "--runner", sys.executable], capture_output=True,
                       text=True)
    return tmp, out, r

  def test_pipeline_and_never_a_valid_reference_with_a_runner(self):
    tmp, out, r = self.run_validate(0)
    self.assertEqual(r.returncode, 0, r.stderr)
    with open(os.path.join(out, "windows_results.json")) as f:
      doc = json.load(f)
    self.assertFalse(doc["host"]["valid_reference"])
    self.assertEqual(doc["suites"]["s"]["records"], 1 + 1)
    self.assertEqual(doc["suites"]["s"]["status"], "ok")
    with zipfile.ZipFile(os.path.join(tmp, "windows_results.zip")) as z:
      self.assertIn("s.txt", z.namelist())

  def test_nonzero_exit_is_reported(self):
    _, out, r = self.run_validate(3)
    self.assertEqual(r.returncode, 1)
    with open(os.path.join(out, "windows_results.json")) as f:
      self.assertEqual(json.load(f)["suites"]["s"]["status"], "nonzero-exit")

  def test_tampered_bundle_is_refused(self):
    tmp = tempfile.mkdtemp()
    make_bundle(tmp, 0)
    mpath = os.path.join(tmp, "manifest.json")
    with open(mpath) as f:
      m = json.load(f)
    m["suites"]["s"]["sha256"] = {"fake.py": "0" * 64}
    with open(mpath, "w") as f:
      json.dump(m, f)
    out = os.path.join(tmp, "results")
    subprocess.run([sys.executable, VALIDATE, "--bundle", tmp, "--out", out,
                    "--runner", sys.executable], capture_output=True)
    with open(os.path.join(out, "windows_results.json")) as f:
      self.assertEqual(json.load(f)["suites"]["s"]["status"],
                       "bundle-corrupt")


class WindowsCompare(unittest.TestCase):

  def test_load_and_banner(self):
    tmp, out, _ = WindowsValidation().run_validate(0)
    d, res = windows_compare.load(os.path.join(tmp, "windows_results.zip"))
    self.assertTrue(os.path.exists(os.path.join(d, "s.txt")))
    md = windows_compare.render({"host": res["host"], "suites": {}})
    self.assertIn("NOT a Windows x86-64 validation", md)

  def test_genuine_host_banner(self):
    host = {"valid_reference": True, "release": "11", "cpu": "x",
            "system": "Windows", "architecture": "AMD64", "wine": False,
            "runner": None}
    md = windows_compare.render({"host": host, "suites": {}})
    self.assertIn("genuine Windows x86-64", md)
    self.assertNotIn("NOT a Windows", md)


if __name__ == "__main__":
  unittest.main()
