"""Digest of everything a lift depends on, so an unchanged one is skipped.

A skipped lift leaves the generated sources untouched, and the build then
recompiles only what changed.
"""
import hashlib


def digest(files, settings):
  """Returns a hex digest of file contents and other lift settings.

  Args:
    files: Paths read by the lift (lifter, images, manifest); missing ones
      count as empty.
    settings: Any value with a stable repr().
  """
  h = hashlib.sha256(repr(settings).encode())
  for path in files:
    h.update(b"\0" + str(path).encode() + b"\0")
    try:
      with open(path, "rb") as f:
        h.update(f.read())
    except (FileNotFoundError, TypeError):
      pass
  return h.hexdigest()


def matches(stamp, value):
  """True if the file `stamp` holds `value`."""
  try:
    with open(stamp) as f:
      return f.read() == value
  except FileNotFoundError:
    return False
