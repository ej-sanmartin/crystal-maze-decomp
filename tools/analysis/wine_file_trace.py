#!/usr/bin/env python3
"""Summarizes game file access from a Wine `+file` trace.

For files under the game directory it reports the order of first open,
failed opens (CreateFileW returning INVALID_HANDLE_VALUE), and per
extension: files, ReadFile calls and bytes actually returned. Reads are
attributed to files through the handle that CreateFileW returned. Only
names and request sizes are read; file contents are never touched.

Usage: wine_file_trace.py <trace.log> [--json FILE]
"""

import argparse
import collections
import json
import re
import sys
from typing import Dict, Iterable

OPEN_RE = re.compile(r'^(\w{4}):trace:file:CreateFileW L"(.*?)" ')
RET_RE = re.compile(r'^(\w{4}):trace:file:CreateFileW returning (\w+)')
READ_RE = re.compile(r'^(\w{4}):trace:file:ReadFile (\w+) \w+ (\d+)')
DONE_RE = re.compile(r'^(\w{4}):trace:file:NtReadFile = SUCCESS \((\d+)\)')
INVALID = {"FFFFFFFF", "ffffffff"}
GAME_MARK = "\\run\\game\\"


def rel_name(raw: str) -> str:
  """Game-relative lower-case name with backslashes, '' if outside."""
  name = raw.replace("\\\\", "\\").replace("/", "\\")
  i = name.lower().find(GAME_MARK)
  if i < 0:
    return ""
  return name[i + len(GAME_MARK):].replace("\\\\", "\\").lstrip(".\\").lower()


def ext_of(name: str) -> str:
  """Extension of the last path component, or '(none)'."""
  leaf = name.rsplit("\\", 1)[-1]
  return leaf.rsplit(".", 1)[-1] if "." in leaf else "(none)"


def summarize(lines: Iterable[str]) -> Dict:
  """Builds the summary dict from an iterable of trace lines."""
  order, missing = [], []
  opens = collections.Counter()
  pending: Dict[str, str] = {}   # thread -> name awaiting its handle
  handles: Dict[str, str] = {}   # handle -> name
  reading: Dict[str, str] = {}   # thread -> name of the last ReadFile
  stats = collections.defaultdict(lambda: [0, 0])  # name -> [reads, bytes]
  for line in lines:
    m = OPEN_RE.match(line)
    if m:
      pending[m.group(1)] = rel_name(m.group(2))
      continue
    m = RET_RE.match(line)
    if m:
      name = pending.pop(m.group(1), "")
      if not name:
        continue
      if m.group(2) in INVALID:
        if name not in missing:
          missing.append(name)
        continue
      handles[m.group(2).lower()] = name
      if name not in opens:
        order.append(name)
      opens[name] += 1
      continue
    m = READ_RE.match(line)
    if m:
      reading[m.group(1)] = handles.get(m.group(2).lower(), "")
      continue
    m = DONE_RE.match(line)
    if m and reading.get(m.group(1)):
      s = stats[reading[m.group(1)]]
      s[0] += 1
      s[1] += int(m.group(2))
  ext = collections.defaultdict(lambda: {"files": 0, "reads": 0, "bytes": 0})
  for n in order:
    e = ext[ext_of(n)]
    e["files"] += 1
    e["reads"] += stats[n][0]
    e["bytes"] += stats[n][1]
  return {"opened_in_order": order, "by_extension": dict(ext),
          "failed_opens": missing,
          "opened_more_than_once": {n: c for n, c in opens.items() if c > 1}}


def main() -> int:
  ap = argparse.ArgumentParser(description=__doc__)
  ap.add_argument("log")
  ap.add_argument("--json")
  a = ap.parse_args()
  with open(a.log, encoding="utf-8", errors="replace") as f:
    s = summarize(f)
  print(f"{len(s['opened_in_order'])} distinct game files opened")
  for k, v in sorted(s["by_extension"].items()):
    print(f"  .{k:8} files={v['files']:3} reads={v['reads']:5} "
          f"bytes={v['bytes']}")
  print("failed opens:", s["failed_opens"])
  print("opened more than once:", len(s["opened_more_than_once"]))
  if a.json:
    with open(a.json, "w") as f:
      json.dump(s, f, indent=1)
  return 0


if __name__ == "__main__":
  sys.exit(main())
