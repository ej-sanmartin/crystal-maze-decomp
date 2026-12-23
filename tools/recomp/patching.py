"""The x86recomp patch series: apply it to the clone, export it again.

Branch `cmr` of the clone is the pinned revision plus
tools/recomp/patches/*.patch, one commit per patch.
"""
import os
import subprocess

PATCH_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "patches")
GIT_ID = ["-c", "user.name=cmr-research", "-c",
          "user.email=noreply@example.invalid"]


def patches():
  """Returns the patch files in the order they apply."""
  return sorted(os.path.join(PATCH_DIR, p) for p in os.listdir(PATCH_DIR)
                if p.endswith(".patch"))


def apply(clone, pin, sh):
  """Puts the clone on branch `cmr` = pin + the patches (git am).

  An existing `cmr` branch is kept as is: it may hold newer work than the
  exported patches (see export()).

  Args:
    clone: The x86recomp clone.
    pin: The revision the patches are based on.
    sh: Command runner taking (cmd, cwd=...), which raises on failure.
  """
  have = subprocess.run(["git", "rev-parse", "--verify", "--quiet", "cmr"],
                        cwd=clone, capture_output=True).returncode == 0
  if have:
    n = subprocess.check_output(["git", "rev-list", "--count",
                                 f"{pin}..cmr"], cwd=clone, text=True).strip()
    sh(["git", "checkout", "--quiet", "cmr"], cwd=clone)
    print(f"branch cmr kept: {n} commits over the pin")
    return
  sh(["git", "checkout", "--quiet", "-b", "cmr", pin], cwd=clone)
  for p in patches():
    sh(["git"] + GIT_ID + ["am", "--quiet", p], cwd=clone)


def export(clone, pin, sh):
  """Regenerates the patch files from the commits of branch `cmr`."""
  for p in patches():
    os.remove(p)
  sh(["git", "format-patch", "--quiet", "--no-signature", "--no-numbered",
      "--zero-commit", "-o", PATCH_DIR, f"{pin}..cmr"], cwd=clone)
