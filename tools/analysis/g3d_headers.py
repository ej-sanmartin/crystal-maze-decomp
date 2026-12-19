"""Extracts function prototypes from a Genesis3D-style public header tree.

The tree is third-party source kept outside version control (local/). Only
derived facts (names, parameter lists, byte sizes) leave this module.

A prototype is a `GENESISAPI <ret> [GENESISCC] name(args);` declaration.
`arg_bytes` is the stack-argument size under the fastcall/stdcall rule that
every argument occupies a multiple of 4 bytes, or None when a struct is
passed by value and its size was not resolved.
"""

from __future__ import annotations

import re
from dataclasses import dataclass
from pathlib import Path
from typing import Dict, List, Optional

BASE_SIZES = {
    "char": 4, "short": 4, "int": 4, "long": 4, "float": 4, "unsigned": 4,
    "signed": 4, "double": 8, "__int64": 8, "int64": 8, "uint64": 8,
    "geFloat": 4, "geDouble": 8, "geBoolean": 4, "uint32": 4, "int32": 4,
    "uint16": 4, "int16": 4, "uint8": 4, "int8": 4, "size_t": 4,
    "HWND": 4, "HANDLE": 4, "DWORD": 4, "BOOL": 4, "uint": 4,
}


@dataclass
class Prototype:
  name: str
  ret: str
  params: List[str]
  arg_bytes: Optional[int]
  header: str  # path relative to the tree root


def strip_comments(text: str) -> str:
  """Removes /* */ and // comments, keeping line structure irrelevant."""
  text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
  return re.sub(r"//[^\n]*", " ", text)


def _balanced(text: str, open_at: int) -> int:
  """Returns the index of the ')' matching the '(' at `open_at`, or -1."""
  depth = 0
  for i in range(open_at, len(text)):
    if text[i] == "(":
      depth += 1
    elif text[i] == ")":
      depth -= 1
      if depth == 0:
        return i
  return -1


def split_params(args: str) -> List[str]:
  """Splits a parameter list on top-level commas."""
  out, depth, cur = [], 0, ""
  for ch in args:
    if ch in "([":
      depth += 1
    elif ch in ")]":
      depth -= 1
    if ch == "," and depth == 0:
      out.append(cur.strip())
      cur = ""
    else:
      cur += ch
  if cur.strip():
    out.append(cur.strip())
  return [p for p in out if p and p != "void"]


def collect_typedefs(text: str) -> Dict[str, Optional[int]]:
  """Maps typedef names to argument-slot bytes (None = struct/union)."""
  sizes: Dict[str, Optional[int]] = {}
  for m in re.finditer(r"typedef\s+(struct|union|enum)\b[^;{]*(\{)?", text):
    kind = m.group(1)
    end = m.end()
    if m.group(2):
      depth, i = 1, m.end()
      while i < len(text) and depth:
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        i += 1
      end = i
    tail = re.match(r"\s*([A-Za-z_]\w*)\s*(?:,\s*\*?\s*\w+)*;", text[end:])
    if tail:
      sizes[tail.group(1)] = 4 if kind == "enum" else None
  for m in re.finditer(r"typedef\s+([A-Za-z_][\w\s]*?)\s+(\w+)\s*;", text):
    base = m.group(1).split()[-1]
    sizes[m.group(2)] = BASE_SIZES.get(base, sizes.get(base, 4))
  return sizes


def param_bytes(param: str, typedefs: Dict[str, Optional[int]]) -> Optional[int]:
  """Stack bytes for one parameter declaration."""
  if "*" in param or "(" in param or "[" in param:
    return 4
  words = [w for w in re.findall(r"[A-Za-z_]\w*", param)
           if w not in ("const", "volatile", "struct", "enum", "unsigned",
                        "signed", "register")]
  if "double" in words or "geDouble" in words or "int64" in words:
    return 8
  for w in words[:-1] or words:  # last word is usually the parameter name
    if w in typedefs:
      return typedefs[w]
    if w in BASE_SIZES:
      return BASE_SIZES[w]
  return 4 if words else None


def parse_text(text: str, header: str,
               typedefs: Dict[str, Optional[int]]) -> List[Prototype]:
  """Finds all GENESISAPI prototypes in one header's text."""
  text = strip_comments(text)
  out: List[Prototype] = []
  for m in re.finditer(r"\bGENESISAPI\b", text):
    semi = text.find(";", m.end())
    paren = text.find("(", m.end())
    if paren < 0 or (0 <= semi < paren):
      continue
    close = _balanced(text, paren)
    if close < 0 or not re.match(r"\s*;", text[close + 1:close + 8]):
      continue
    head = text[m.end():paren].replace("GENESISCC", " ").split()
    if not head:
      continue
    name = re.sub(r"^\*+", "", head[-1])
    ret = " ".join(head[:-1]) + (" *" if head[-1].startswith("*") else "")
    params = split_params(text[paren + 1:close])
    sizes = [param_bytes(p, typedefs) for p in params]
    total = None if None in sizes else sum(sizes)  # type: ignore[arg-type]
    out.append(Prototype(name, ret.strip(), params, total, header))
  return out


def parse_tree(root: str) -> List[Prototype]:
  """Parses every .h/.H file under `root`; duplicate names keep the first."""
  base = Path(root)
  files = sorted(p for p in base.rglob("*") if p.suffix.lower() == ".h")
  texts = {p: p.read_text(errors="replace") for p in files}
  typedefs: Dict[str, Optional[int]] = {}
  for t in texts.values():
    typedefs.update(collect_typedefs(strip_comments(t)))
  seen: Dict[str, Prototype] = {}
  for p, t in texts.items():
    for proto in parse_text(t, str(p.relative_to(base)), typedefs):
      seen.setdefault(proto.name, proto)
  return list(seen.values())
