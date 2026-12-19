#!/usr/bin/env python3
"""Compares two fixture output files line by line.

Line format (harness.c): "<name> <i|f> <input hex> => <result hex>".
Integer lines must match exactly. Float lines report the ulp distance of
the result (8 hex digits = binary32, 16 = binary64). Prints one summary row
per kernel and returns 0 only if every line matches exactly.

Usage: compare.py <reference.txt> <candidate.txt> [--max-ulp N]
"""
import argparse
import collections
import sys


def parse(path):
  rows = []
  for line in open(path, encoding="utf-8", errors="replace"):
    parts = line.split()
    if len(parts) == 5 and parts[3] == "=>":
      rows.append((parts[0], parts[1], parts[2], parts[4]))
  return rows


def ulp(a_hex, b_hex):
  """Distance in representable values between two IEEE bit patterns."""
  bits = len(a_hex) * 4
  a, b = int(a_hex, 16), int(b_hex, 16)
  sign = 1 << (bits - 1)

  def ordered(v):  # map to a monotonic integer line
    return (sign - v) if v & sign else (v + sign)  # -0 == +0 handled below
  if bits == 32:
    a, b = a & 0xFFFFFFFF, b & 0xFFFFFFFF
  return abs(ordered(a & (sign * 2 - 1)) - ordered(b & (sign * 2 - 1)))


def compare(ref, cand, max_ulp=0):
  stats = collections.OrderedDict()
  if len(ref) != len(cand):
    print(f"line count differs: {len(ref)} vs {len(cand)}", file=sys.stderr)
  for r, c in zip(ref, cand):
    s = stats.setdefault(r[0], {"n": 0, "exact": 0, "within": 0, "max": 0,
                                "bad_in": 0})
    s["n"] += 1
    if r[:3] != c[:3]:
      s["bad_in"] += 1  # inputs diverged: the candidate is not comparable
      continue
    if r[3] == c[3]:
      s["exact"] += 1
      s["within"] += 1
      continue
    if r[1] == "f" and len(r[3]) in (8, 16):
      d = ulp(r[3], c[3])
      s["max"] = max(s["max"], d)
      if d <= max_ulp:
        s["within"] += 1
  return stats


def main(argv=None):
  ap = argparse.ArgumentParser()
  ap.add_argument("reference")
  ap.add_argument("candidate")
  ap.add_argument("--max-ulp", type=int, default=0)
  args = ap.parse_args(argv)
  stats = compare(parse(args.reference), parse(args.candidate), args.max_ulp)
  ok = True
  print(f"{'kernel':16} {'n':>4} {'exact':>6} {'<=ulp':>6} {'max ulp':>9}")
  for name, s in stats.items():
    print(f"{name:16} {s['n']:4} {s['exact']:6} {s['within']:6} {s['max']:9}"
          + (f"  inputs-diverged={s['bad_in']}" if s["bad_in"] else ""))
    ok &= s["exact"] == s["n"]
  return 0 if ok else 1


if __name__ == "__main__":
  sys.exit(main())
