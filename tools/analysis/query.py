#!/usr/bin/env python3
"""Query the TSV exports produced by the Ghidra export scripts.

Usage: query.py <program-name> <command> [args]
Commands:
  summary                   counts, sections, biggest functions
  func <addr>               info, callers, callees, strings, imports used
  callers <addr> | callees <addr>
  tree <addr> [depth]       call tree (default depth 2)
  strings <regex>           strings matching regex, with referencing funcs
  imp <regex>               imports matching regex and the functions using them
  stringsin <addr>          strings referenced by a function
Addresses are hex without 0x (as in Ghidra), e.g. 00455cba.
"""

from __future__ import annotations

import csv
import re
import sys
from collections import defaultdict
from pathlib import Path

EXPORT = Path(__file__).resolve().parents[2] / "local/analysis/ghidra_export"


def rows(prog: str, name: str):
  with open(EXPORT / prog / name, newline="", encoding="utf-8") as f:
    return list(csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE))


class Db:
  """In-memory index of one program's exports."""

  def __init__(self, prog: str):
    self.funcs = {r["address"]: r for r in rows(prog, "functions.tsv")}
    self.calls = rows(prog, "calls.tsv")
    self.strings = rows(prog, "strings.tsv")
    self.imports = rows(prog, "imports.tsv")
    self.xrefs = rows(prog, "xrefs.tsv")
    self.callees = defaultdict(set)
    self.callers = defaultdict(set)
    for c in self.calls:
      self.callees[c["caller"]].add(c["callee"])
      self.callers[c["callee"]].add(c["caller"])
    self.str_by_func = defaultdict(list)
    for s in self.strings:
      for fa in filter(None, s["referencing_functions"].split(",")):
        self.str_by_func[fa].append(s)
    self.imp_by_func = defaultdict(set)
    for i in self.imports:
      for fa in filter(None, i["users"].split(",")):
        self.imp_by_func[fa].add(f"{i['library']}!{i['name']}")

  def name(self, a: str) -> str:
    f = self.funcs.get(a)
    return f"{a} {f['name']}" if f else a


def show_func(db: Db, a: str) -> None:
  f = db.funcs.get(a)
  if not f:
    print("unknown function")
    return
  print(f"{a} name={f['name']} size={f['size']} conv={f['convention']} "
        f"params={f['params']} thunk={f['thunk']} src={f['source']}")
  print("callers:", ", ".join(sorted(db.callers[a])) or "-")
  print("callees:", ", ".join(sorted(db.callees[a])) or "-")
  print("imports:", ", ".join(sorted(db.imp_by_func[a])) or "-")
  for s in db.str_by_func[a]:
    print(f"  str {s['address']}: {s['value'][:100]}")


def tree(db: Db, a: str, depth: int, seen=None, ind=0) -> None:
  seen = seen if seen is not None else set()
  mark = " (seen)" if a in seen else ""
  size = db.funcs.get(a, {}).get("size", "?")
  print("  " * ind + f"{db.name(a)} [{size}]{mark}")
  if a in seen or ind >= depth:
    return
  seen.add(a)
  for c in sorted(db.callees[a]):
    tree(db, c, depth, seen, ind + 1)


def main() -> int:
  if len(sys.argv) < 3:
    print(__doc__)
    return 2
  db = Db(sys.argv[1])
  cmd, args = sys.argv[2], sys.argv[3:]
  if cmd == "summary":
    big = sorted(db.funcs.values(), key=lambda r: -int(r["size"]))[:15]
    print(len(db.funcs), "functions;", len(db.strings), "strings;",
          len(db.imports), "imports;", len(db.calls), "call edges")
    for r in big:
      print(f"  {r['address']} {r['name']} size={r['size']}")
  elif cmd == "func":
    show_func(db, args[0])
  elif cmd == "callers":
    print("\n".join(db.name(c) for c in sorted(db.callers[args[0]])))
  elif cmd == "callees":
    print("\n".join(db.name(c) for c in sorted(db.callees[args[0]])))
  elif cmd == "tree":
    tree(db, args[0], int(args[1]) if len(args) > 1 else 2)
  elif cmd == "strings":
    pat = re.compile(args[0], re.I)
    for s in db.strings:
      if pat.search(s["value"]):
        print(f"{s['address']} [{s['referencing_functions']}] "
              f"{s['value'][:110]}")
  elif cmd == "imp":
    pat = re.compile(args[0], re.I)
    for i in db.imports:
      if pat.search(i["library"] + "!" + i["name"]):
        print(f"{i['library']}!{i['name']} -> {i['users']}")
  elif cmd == "stringsin":
    for s in db.str_by_func[args[0]]:
      print(f"{s['address']}: {s['value'][:120]}")
  return 0


if __name__ == "__main__":
  sys.exit(main())
