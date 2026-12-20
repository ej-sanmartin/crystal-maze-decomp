#!/usr/bin/env python3
"""Scans an x86recomp checkout for the HLE (Win32 API) entries it provides.

The runtime registers each emulated export with HLE/HLE64/HLE_NAMED
macros. This reads the sources (no build needed) and classifies each body
heuristically, because "has an entry" is not "is supported":

  implemented  a body that does work
  partial      the body warns, rejects or documents an unsupported case
  stub         the body only returns a constant (or nothing)
  alias        (HLE_ALIAS) the entry of another DLL answers: it takes that
               entry's status
  data         (DataExport) an exported data symbol: implemented
  declared     the name is listed (Exports/Vtable) but has no body: a call
               is a fatal error

The classification is a source heuristic, not a verification: only the
differential suites (tools/recomp/regress.py) show behaviour.

Usage: hle_registry.py [--src DIR] [--json FILE]
"""
import argparse
import collections
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../.."))
DEFAULT_SRC = os.path.join(ROOT, "local/third_party/recomp/x86recomp/src/runtime")

MACRO = re.compile(r'\b(HLE_NAMED_X|HLE_NAMED|HLE64|HLE)\s*\(')
EXPORTS = re.compile(r'\bExports\s+\w+\s*\{\s*"([^"]+)"\s*,\s*\{(.*?)\}\s*\}\s*;',
                     re.S)
ALIAS = re.compile(r'\bHLE_ALIAS\(\s*"([^"]+)"\s*,\s*(\w+)\s*,\s*"([^"]+)"\s*\)')
DATA = re.compile(r'\bDataExport\s+\w+\(\s*"([^"]+)"\s*,\s*"([^"]+)"')
VTABLE = re.compile(r'com::Vtable\(\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*\{(.*?)\}\s*\)',
                    re.S)
WEAK_WORDS = re.compile(r'not (supported|implemented)|unsupported|TODO|'
                        r'approximat|ignored|no-?op|stub|WarnF\(|'
                        r'DDERR_UNSUPPORTED|E_NOTIMPL', re.I)
TRIVIAL = re.compile(r'^\{\s*(\(void\)\s*\w+\s*;\s*)*(return\s+[\w:.\-+x]+\s*;)?\s*\}$')


def _strip(text):
  """Removes comments (keeps strings; good enough for classification)."""
  text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
  return re.sub(r'//[^\n]*', '', text)


def _body(text, start):
  """Returns (body, end) for the first balanced {...} at/after `start`."""
  i = text.find('{', start)
  if i < 0:
    return "", start
  depth, j, n = 0, i, len(text)
  while j < n:
    ch = text[j]
    if ch in "\"'":
      q = ch
      j += 1
      while j < n and text[j] != q:
        j += 2 if text[j] == '\\' else 1
    elif ch == '{':
      depth += 1
    elif ch == '}':
      depth -= 1
      if depth == 0:
        return text[i:j + 1], j + 1
    j += 1
  return text[i:], n


def _args(text, open_paren):
  """Splits the macro arguments up to the matching ')'."""
  depth, out, cur, j = 0, [], "", open_paren
  while j < len(text):
    ch = text[j]
    if ch == '(':
      depth += 1
      if depth > 1:
        cur += ch
    elif ch == ')':
      depth -= 1
      if depth == 0:
        out.append(cur.strip())
        return out, j + 1
      cur += ch
    elif ch == ',' and depth == 1:
      out.append(cur.strip())
      cur = ""
    else:
      cur += ch
    j += 1
  return out, j


def _comment_block(text, pos):
  """The `//` comment lines directly above the macro at `pos`."""
  lines = text[:pos].split("\n")[:-1]
  out = []
  while lines and lines[-1].strip().startswith("//"):
    out.append(lines.pop())
  return "\n".join(reversed(out))


def classify(raw_body):
  """Returns implemented/partial/stub for one handler body."""
  clean = _strip(raw_body)
  flat = re.sub(r'\s+', ' ', clean).strip()
  if TRIVIAL.match(flat):
    return "stub"
  if WEAK_WORDS.search(raw_body):
    return "partial"
  return "implemented"


def scan(src):
  """Returns {(dll, name): entry} for a runtime source directory."""
  reg = {}
  declared = collections.defaultdict(set)
  DATA_SEEN, ALIASES_SEEN = [], []
  for dirpath, _, files in os.walk(src):
    for fn in sorted(files):
      if not fn.endswith((".cpp", ".h")):
        continue
      path = os.path.join(dirpath, fn)
      with open(path, errors="replace") as f:
        text = f.read()
      for m in EXPORTS.finditer(text):
        for n in re.findall(r'"([^"]+)"', m.group(2)):
          declared[m.group(1)].add(n)
      for m in DATA.finditer(text):
        DATA_SEEN.append((m.group(1), m.group(2)))
      for m in ALIAS.finditer(text):
        line = text.count("\n", 0, m.start()) + 1
        ALIASES_SEEN.append((m.group(1), m.group(2), m.group(3),
                             f"{os.path.relpath(path, src)}:{line}"))
      for m in VTABLE.finditer(text):
        for n in re.findall(r'"([^"]+)"', m.group(3)):
          declared[m.group(1)].add(m.group(2) + "::" + n)
      for m in MACRO.finditer(text):
        kind = m.group(1)
        a, end = _args(text, m.end() - 1)
        if len(a) < 3 or not a[0].startswith('"'):
          continue
        dll = a[0].strip('"')
        name = a[1].strip('"') if kind.startswith("HLE_NAMED") else a[1]
        nargs = a[3] if kind.startswith("HLE_NAMED") else a[2]
        body, _ = _body(text, end)
        line = text.count("\n", 0, m.start()) + 1
        # comment text just before the macro counts as documentation
        pre = _comment_block(text, m.start())
        status = classify(body)
        if (status == "implemented" and len(body) < 120 and
            re.search(r'\b(stub|not implemented)', pre, re.I)):
          status = "stub"
        reg[(dll, name)] = {"dll": dll, "name": name, "nargs": nargs,
                            "status": status,
                            "src": f"{os.path.relpath(path, src)}:{line}"}
  for dll, name in DATA_SEEN:
    reg.setdefault((dll, name), {"dll": dll, "name": name, "nargs": None,
                                 "status": "implemented", "src": "data"})
  for dll, name, target, src in ALIASES_SEEN:  # after all handlers are known
    t = reg.get((target, name))
    if t:
      reg[(dll, name)] = dict(t, dll=dll, src=src)
  for dll, names in declared.items():
    for n in names:
      reg.setdefault((dll, n), {"dll": dll, "name": n, "nargs": None,
                                "status": "declared", "src": ""})
  return reg


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  ap.add_argument("--src", default=DEFAULT_SRC)
  ap.add_argument("--json")
  a = ap.parse_args()
  reg = scan(a.src)
  rows = sorted(reg.values(), key=lambda e: (e["dll"], e["name"]))
  if a.json:
    json.dump(rows, open(a.json, "w"), indent=1)
  by = collections.Counter((e["dll"], e["status"]) for e in rows)
  for (dll, st), n in sorted(by.items()):
    print(f"{dll:20s} {st:12s} {n}")
  return 0


if __name__ == "__main__":
  sys.exit(main())
