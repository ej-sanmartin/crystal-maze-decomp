#!/usr/bin/env python3
"""Surveys tagged-container resource files under a directory (read-only).

Prints per-extension counts of container kind, body-marker presence, header
size, and size ranges. Does not decode payloads.
"""

from __future__ import annotations

import collections
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] /
                       "binary_inspection"))

from binreader import BinaryReadError  # noqa: E402
from containers import inspect_tagged_container  # noqa: E402
from hexview import entropy  # noqa: E402


def main(root: str) -> int:
  stats = collections.defaultdict(lambda: collections.Counter())
  sizes = collections.defaultdict(list)
  ents = collections.defaultdict(list)
  bad = []
  for p in sorted(Path(root).rglob("*")):
    if not p.is_file():
      continue
    data = p.read_bytes()
    ext = p.suffix.lower()
    try:
      c = inspect_tagged_container(data)
    except BinaryReadError:
      continue
    key = (ext, c.kind)
    stats[key]["files"] += 1
    stats[key]["has_body_marker"] += c.body_marker is not None
    stats[key][f"start@{c.start_offset}"] += 1
    sizes[key].append(len(data))
    ents[key].append(entropy(data[c.body_marker or c.start_offset:]))
    if c.body_marker is None:
      bad.append(str(p))
  for key, c in sorted(stats.items()):
    n = c["files"]
    print(f"{key[0]:8s} kind={key[1]:4s} files={n:3d} "
          f"body_marker={c['has_body_marker']}/{n} "
          f"size={min(sizes[key])}..{max(sizes[key])} "
          f"body_entropy={min(ents[key]):.2f}..{max(ents[key]):.2f}")
  print("without .BODY marker:", bad or "none")
  return 0


if __name__ == "__main__":
  sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else "."))
