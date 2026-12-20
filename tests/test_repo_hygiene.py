"""Repository hygiene: nothing derived from the game or binary is tracked."""
import os
import subprocess
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
BAD_EXT = {".exe", ".dll", ".bin", ".zip", ".lib", ".pdb", ".dylib", ".so",
           ".o", ".obj", ".wld3", ".ogg", ".wav", ".png", ".jpg", ".tsv"}
MAGIC = (b"MZ", b"\x7fELF", b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe", b"PK")
MAX_BYTES = 1 << 20
# README cover art committed by the repository owner; flagged for review.
ALLOWED = {"images/crystal-maze.jpg"}


def tracked():
  """Returns the tracked paths (empty list outside a git checkout)."""
  try:
    out = subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT)
  except (OSError, subprocess.CalledProcessError):
    return []
  return [p for p in out.decode().split("\0") if p]


class TrackedFiles(unittest.TestCase):

  def test_no_binaries_or_local_files(self):
    for path in tracked():
      if path in ALLOWED:
        continue
      full = os.path.join(ROOT, path)
      if not os.path.isfile(full):
        continue
      self.assertFalse(path.startswith("local/"), path)
      self.assertNotIn(os.path.splitext(path)[1].lower(), BAD_EXT, path)
      self.assertLess(os.path.getsize(full), MAX_BYTES, path)
      with open(full, "rb") as f:
        self.assertFalse(f.read(4).startswith(MAGIC), path)


if __name__ == "__main__":
  unittest.main()
