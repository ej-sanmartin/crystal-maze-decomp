"""Validates a user-supplied Crystal Maze installation (read-only)."""

import hashlib
import os
import sys
from dataclasses import dataclass, field
from typing import List

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(
    os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "binary_inspection"))

from pe import parse_pe  # noqa: E402

import manifest  # noqa: E402


@dataclass
class Report:
  """Outcome of validate_install.

  errors block a launch; warnings are informational (e.g. other build).
  """
  errors: List[str] = field(default_factory=list)
  warnings: List[str] = field(default_factory=list)
  ok_files: List[str] = field(default_factory=list)

  @property
  def ok(self) -> bool:
    return not self.errors


def sha256_file(path: str) -> str:
  """Returns the hex SHA-256 of a file, read in chunks."""
  digest = hashlib.sha256()
  with open(path, "rb") as handle:
    for chunk in iter(lambda: handle.read(1 << 20), b""):
      digest.update(chunk)
  return digest.hexdigest()


def _is_i386_pe(path: str) -> bool:
  """Returns True if path parses as a 32-bit x86 PE image."""
  with open(path, "rb") as handle:
    data = handle.read()
  try:
    image = parse_pe(data)
  except Exception:  # Any parse failure means "not a usable PE".
    return False
  return image.machine == manifest.MACHINE_I386 and not image.is_pe32_plus


def validate_install(root: str) -> Report:
  """Checks required files, hashes and PE architecture under root.

  Args:
    root: directory containing Maze.exe.

  Returns:
    A Report. Nothing under root is modified.
  """
  report = Report()
  if not os.path.isdir(root):
    report.errors.append(f"not a directory: {root}")
    return report
  for rel, expected in manifest.CORE_FILES.items():
    path = os.path.join(root, *rel.split("/"))
    if not os.path.isfile(path):
      report.errors.append(f"missing required file: {rel}")
      continue
    if rel.lower().endswith((".exe", ".dll")) and not _is_i386_pe(path):
      report.errors.append(f"not a 32-bit x86 PE: {rel}")
      continue
    if sha256_file(path) != expected:
      report.warnings.append(f"hash differs from known build: {rel}")
    else:
      report.ok_files.append(rel)
  for rel in manifest.EXPECTED_DATA:
    if not os.path.exists(os.path.join(root, *rel.split("/"))):
      report.warnings.append(f"expected data not found: {rel}")
  return report
