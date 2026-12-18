"""Unit tests for tools/launch using synthetic installs only."""

import contextlib
import io
import os
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "launch"))
sys.path.insert(0, os.path.join(ROOT, "tests", "fixtures"))

import cmr_launch  # noqa: E402
import diagnose  # noqa: E402
import macos  # noqa: E402
import manifest  # noqa: E402
import synthetic  # noqa: E402
import validate  # noqa: E402
import windows  # noqa: E402


def make_install(root, skip=None):
  """Creates a synthetic install tree with valid 32-bit PE stubs."""
  for rel in manifest.CORE_FILES:
    if rel == skip:
      continue
    path = os.path.join(root, *rel.split("/"))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as handle:
      handle.write(synthetic.build_pe32())


class ValidateTest(unittest.TestCase):

  def test_complete_install_has_no_errors(self):
    with tempfile.TemporaryDirectory() as root:
      make_install(root)
      report = validate.validate_install(root)
      self.assertTrue(report.ok)
      # Synthetic bytes never match the real hashes.
      self.assertTrue(any("hash differs" in w for w in report.warnings))

  def test_missing_file_is_error(self):
    with tempfile.TemporaryDirectory() as root:
      make_install(root, skip="WebDriver/webdriver.dll")
      report = validate.validate_install(root)
      self.assertFalse(report.ok)
      self.assertIn("missing required file: WebDriver/webdriver.dll",
                    report.errors)

  def test_non_pe_is_error(self):
    with tempfile.TemporaryDirectory() as root:
      make_install(root)
      with open(os.path.join(root, "Maze.exe"), "wb") as handle:
        handle.write(b"not a pe")
      self.assertIn("not a 32-bit x86 PE: Maze.exe",
                    validate.validate_install(root).errors)

  def test_not_a_directory(self):
    self.assertFalse(validate.validate_install("/nonexistent/xyz").ok)

  def test_matching_hash_is_recognized(self):
    with tempfile.TemporaryDirectory() as root:
      make_install(root)
      path = os.path.join(root, "Maze.exe")
      digest = validate.sha256_file(path)
      original = manifest.CORE_FILES["Maze.exe"]
      manifest.CORE_FILES["Maze.exe"] = digest
      try:
        self.assertIn("Maze.exe", validate.validate_install(root).ok_files)
      finally:
        manifest.CORE_FILES["Maze.exe"] = original


class DiagnoseTest(unittest.TestCase):

  def test_com_not_registered(self):
    text = "err:ole:create_server class {fa13a9fa-ca9b-11d2-9780-" \
           "00104b242ea3} not registered"
    findings = diagnose.diagnose(text)
    self.assertEqual(findings[0][0], "error")

  def test_optional_clsid_is_info_only(self):
    text = "class {a62fa99e-922e-4eca-a1d9-b54ef294a3cc} not registered"
    self.assertEqual([s for s, _ in diagnose.diagnose(text)], ["info"])

  def test_clean_log_has_no_findings(self):
    self.assertEqual(diagnose.diagnose("fixme:atl:AtlAxWinInit"), [])

  def test_gl_and_wow64(self):
    text = "GL_INVALID_FRAMEBUFFER_OPERATION wow64cpu.dll+0x1135"
    severities = sorted(s for s, _ in diagnose.diagnose(text))
    self.assertEqual(severities, ["error", "warning"])


class MacosTest(unittest.TestCase):

  def test_env_sets_prefix_and_drops_winearch(self):
    os.environ["WINEARCH"] = "win32"
    try:
      env = macos.wine_env("/x/local")
    finally:
      del os.environ["WINEARCH"]
    self.assertEqual(env["WINEPREFIX"], "/x/local/wine/prefix-cx")
    self.assertNotIn("WINEARCH", env)
    self.assertTrue(env["DYLD_FALLBACK_LIBRARY_PATH"].startswith(
        "/x/local/tools/cx-runtime:"))

  def test_to_wine_path(self):
    self.assertEqual(macos.to_wine_path("/a/b c"), "Z:\\a\\b c")

  def test_registry_commands_use_32bit_view(self):
    cmds = macos.registry_commands("/rt", "/s/game")
    self.assertEqual(len(cmds), 2)
    for cmd in cmds:
      self.assertIn("/reg:32", cmd)
      self.assertIn(manifest.WEBDRIVER_CLSID, cmd[3])
    self.assertIn("Z:\\s\\game\\WebDriver\\webdriver.dll", cmds[0])
    self.assertIn("Apartment", cmds[1])

  def test_stage_copies_and_leaves_source_untouched(self):
    with tempfile.TemporaryDirectory() as base:
      src = os.path.join(base, "src")
      make_install(src)
      before = validate.sha256_file(os.path.join(src, "Maze.exe"))
      local = os.path.join(base, "local")
      dst = macos.paths(local)["stage"]
      self.assertIn(macos.stage_install(src, local), ("cloned", "copied"))
      self.assertTrue(os.path.isfile(os.path.join(dst, "Maze.exe")))
      self.assertEqual(macos.stage_install(src, local), "exists")
      with open(os.path.join(dst, "Maze.exe"), "ab") as handle:
        handle.write(b"x")
      self.assertEqual(
          validate.sha256_file(os.path.join(src, "Maze.exe")), before)
      macos.stage_install(src, local, refresh=True)
      self.assertEqual(
          validate.sha256_file(os.path.join(dst, "Maze.exe")), before)

  def test_register_creates_prefix_parent_and_runs_reg(self):
    with tempfile.TemporaryDirectory() as base:
      local = os.path.join(base, "local")
      bindir = os.path.join(macos.paths(local)["runtime"], "wswine.bundle",
                            "bin")
      os.makedirs(bindir)
      calls = os.path.join(base, "calls.txt")
      for name in ("wine", "wineserver"):
        path = os.path.join(bindir, name)
        with open(path, "w") as handle:
          handle.write(f"#!/bin/sh\nprintf '%s\\n' \"$*\" >> '{calls}'\n")
        os.chmod(path, 0o755)
      macos.register_webdriver(local)
      self.assertTrue(os.path.isdir(os.path.join(local, "wine")))
      lines = open(calls).read().splitlines()
      self.assertEqual(len(lines), 3)  # two reg adds, one wineserver -k
      self.assertTrue(lines[0].startswith("reg add"))
      self.assertEqual(lines[2], "-k")

  def test_register_failure_reports_stderr(self):
    with tempfile.TemporaryDirectory() as base:
      local = os.path.join(base, "local")
      bindir = os.path.join(macos.paths(local)["runtime"], "wswine.bundle",
                            "bin")
      os.makedirs(bindir)
      path = os.path.join(bindir, "wine")
      with open(path, "w") as handle:
        handle.write("#!/bin/sh\necho boom >&2\nexit 1\n")
      os.chmod(path, 0o755)
      with self.assertRaisesRegex(RuntimeError, "boom"):
        macos.register_webdriver(local)

  def test_stage_refuses_source_equal_to_stage(self):
    with tempfile.TemporaryDirectory() as base:
      local = os.path.join(base, "local")
      os.makedirs(macos.paths(local)["stage"])
      with self.assertRaises(ValueError):
        macos.stage_install(macos.paths(local)["stage"], local, True)


class WindowsAndCliTest(unittest.TestCase):

  def test_regfile_escapes_backslashes(self):
    text = windows.regfile_text("C:\\Games\\Crystal Maze")
    self.assertIn("WOW6432Node\\CLSID\\" + manifest.WEBDRIVER_CLSID, text)
    expected = r'@="C:\\Games\\Crystal Maze\\WebDriver\\webdriver.dll"'
    self.assertIn(expected, text)
    self.assertIn('"ThreadingModel"="Apartment"', text)

  def test_cli_validate_exit_codes(self):
    with tempfile.TemporaryDirectory() as root:
      make_install(root)
      with contextlib.redirect_stdout(io.StringIO()):
        self.assertEqual(cmr_launch.main(["validate", root]), 0)
        os.remove(os.path.join(root, "Maze.exe"))
        self.assertEqual(cmr_launch.main(["validate", root]), 1)

  def test_cli_diagnose_exit_code(self):
    with tempfile.NamedTemporaryFile("w", suffix=".log") as log:
      log.write("Bad CPU type in executable")
      log.flush()
      with contextlib.redirect_stdout(io.StringIO()):
        self.assertEqual(cmr_launch.main(["diagnose", log.name]), 1)

  def test_forbidden_installers_not_in_core_files(self):
    for name in manifest.FORBIDDEN_TO_RUN:
      self.assertNotIn(name, manifest.CORE_FILES)


if __name__ == "__main__":
  unittest.main()
