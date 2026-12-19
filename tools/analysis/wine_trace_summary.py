#!/usr/bin/env python3
"""Summarizes a WINEDEBUG trace log in one streaming pass.

Extracts (a) the DLL load sequence from `+loaddll`, and (b) per-channel
function-call counts plus fixme/err/warn lines for the other channels, so
static hypotheses ("which driver/audio backend/interfaces are used") can be
compared with observation. Handles multi-hundred-MB logs.

Wine trace line shape: `<tid>:<class>:<channel>:<function> <message>`.

Usage: wine_trace_summary.py <log> [--top N] [--json FILE]
"""

import argparse
import collections
import json
import re
import sys

LINE = re.compile(rb"^[0-9a-f]{4}:(trace|fixme|warn|err):(\w+):(\w+)\s?(.*)")
LOAD = re.compile(r'Loaded L?"([^"]+)" at ([0-9A-Fa-f]+): (native|builtin)')


def summarize(path: str, top: int = 12) -> dict:
  """Returns a dict summary of the log at `path`.

  Args:
    path: Wine log file.
    top: How many functions / messages to keep per channel.

  Returns:
    {"loads": [[module, base, kind], ...] (first load of each module),
     "channels": {channel: {"lines": n, "top_functions": [[f, n], ...]}},
     "problems": {channel: [[class, function, message, n], ...]},
     "total_lines": n}
  """
  loads, seen = [], set()
  funcs = collections.defaultdict(collections.Counter)
  lines = collections.Counter()
  problems = collections.defaultdict(collections.Counter)
  total = 0
  with open(path, "rb") as handle:
    for raw in handle:
      total += 1
      m = LINE.match(raw)
      if not m:
        continue
      cls, chan, func, msg = (x.decode("latin-1") for x in m.groups())
      if chan == "loaddll":
        lm = LOAD.search(msg)
        if lm and lm.group(1).lower() not in seen:
          seen.add(lm.group(1).lower())
          loads.append([lm.group(1), lm.group(2), lm.group(3)])
        continue
      lines[chan] += 1
      funcs[chan][func] += 1
      if cls in ("fixme", "err", "warn"):
        problems[chan][(cls, func, msg[:110])] += 1
  return {
      "total_lines": total,
      "loads": loads,
      "channels": {c: {"lines": lines[c],
                       "top_functions": funcs[c].most_common(top)}
                   for c in lines},
      "problems": {c: [[*k, n] for k, n in cnt.most_common(top)]
                   for c, cnt in problems.items()},
  }


def main() -> int:
  ap = argparse.ArgumentParser(description=__doc__)
  ap.add_argument("log")
  ap.add_argument("--top", type=int, default=12)
  ap.add_argument("--json")
  a = ap.parse_args()
  s = summarize(a.log, a.top)
  if a.json:
    json.dump(s, open(a.json, "w"), indent=1)
  print(f"lines={s['total_lines']}  unique modules loaded={len(s['loads'])}")
  for mod, base, kind in s["loads"]:
    print(f"  {kind:8} {base:>8}  {mod}")
  for chan, c in sorted(s["channels"].items(), key=lambda x: -x[1]["lines"]):
    print(f"[{chan}] {c['lines']} lines; top: " + ", ".join(
        f"{f}={n}" for f, n in c["top_functions"][:6]))
  for chan, items in s["problems"].items():
    print(f"[{chan}] problems:")
    for cls, func, msg, n in items[:5]:
      print(f"   {n:6}x {cls} {func} {msg}")
  return 0


if __name__ == "__main__":
  sys.exit(main())
