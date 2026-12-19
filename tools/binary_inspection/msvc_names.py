"""Decoder for 32-bit Microsoft VC6-era decorated export names.

Handles the three forms seen in PE export tables:
  * plain C names ("name"),
  * C decoration ("_name@N" stdcall, "@name@N" fastcall, "_name" cdecl),
  * C++ mangling ("?name@scope@@<encoding>"), enough to recover the calling
    convention, return type, parameter types and stack argument bytes.

It is not a full undname: template arguments, pointer-to-member data and
x64 forms are out of scope and reported as `ok=False` rather than guessed.
"""

from __future__ import annotations

from dataclasses import dataclass, field
from typing import List, Optional, Tuple

CALLCONV = {"A": "cdecl", "B": "cdecl", "C": "pascal", "D": "pascal",
            "E": "thiscall", "F": "thiscall", "G": "stdcall", "H": "stdcall",
            "I": "fastcall", "J": "fastcall"}
# type letter -> (name, bytes in an argument slot)
BUILTIN = {"C": ("signed char", 4), "D": ("char", 4),
           "E": ("unsigned char", 4), "F": ("short", 4),
           "G": ("unsigned short", 4), "H": ("int", 4),
           "I": ("unsigned int", 4), "J": ("long", 4),
           "K": ("unsigned long", 4), "M": ("float", 4),
           "N": ("double", 8), "O": ("long double", 8), "X": ("void", 0)}
UNDERSCORE = {"N": ("bool", 4), "J": ("__int64", 8), "K": ("unsigned __int64", 8),
              "W": ("wchar_t", 4), "D": ("__int8", 4), "E": ("unsigned __int8", 4),
              "F": ("__int16", 4), "G": ("unsigned __int16", 4),
              "H": ("__int32", 4), "I": ("unsigned __int32", 4)}


@dataclass
class Ctype:
  text: str
  size: Optional[int]  # bytes in the argument area; None = by-value aggregate


@dataclass
class Decoded:
  raw: str
  kind: str  # "c", "c-stdcall", "c-fastcall", "c-cdecl", "cxx"
  name: str  # base name (C) or qualified name (C++)
  ok: bool = True
  convention: str = ""
  scope: List[str] = field(default_factory=list)
  member: bool = False
  ret: str = ""
  params: List[Ctype] = field(default_factory=list)
  arg_bytes: Optional[int] = None  # None when an aggregate by value hides it
  error: str = ""


def decode_c(raw: str) -> Decoded:
  """Decodes C-style decoration (no '?' prefix)."""
  if raw.startswith("@") and raw.count("@") >= 2:
    base, _, n = raw[1:].rpartition("@")
    if n.isdigit():
      return Decoded(raw, "c-fastcall", base, convention="fastcall",
                     arg_bytes=int(n))
  if raw.startswith("_") and "@" in raw:
    base, _, n = raw[1:].rpartition("@")
    if n.isdigit():
      return Decoded(raw, "c-stdcall", base, convention="stdcall",
                     arg_bytes=int(n))
  if raw.startswith("_"):
    return Decoded(raw, "c-cdecl", raw[1:], convention="cdecl")
  return Decoded(raw, "c", raw)


class _Parser:
  def __init__(self, s: str, pos: int):
    self.s, self.pos = s, pos
    self.names: List[str] = []
    self.types: List[Ctype] = []

  def peek(self) -> str:
    return self.s[self.pos] if self.pos < len(self.s) else ""

  def take(self) -> str:
    c = self.peek()
    if not c:
      raise ValueError("unexpected end")
    self.pos += 1
    return c

  def fragment(self) -> str:
    """Reads one name fragment or a 0-9 back-reference; consumes the '@'."""
    c = self.peek()
    if c.isdigit():
      self.pos += 1
      return self.names[int(c)]
    end = self.s.index("@", self.pos)
    frag = self.s[self.pos:end]
    self.pos = end + 1
    if frag not in self.names:
      self.names.append(frag)
    return frag

  def qualified(self) -> List[str]:
    parts = []
    while self.peek() != "@":
      parts.append(self.fragment())
    self.pos += 1  # closing '@'
    return parts

  def ctype(self, top: bool = False) -> Ctype:
    start = self.pos
    c = self.take()
    if c.isdigit():
      return self.types[int(c)]
    if c in BUILTIN:
      n, sz = BUILTIN[c]
      t = Ctype(n, sz)
    elif c == "_":
      n, sz = UNDERSCORE[self.take()]
      t = Ctype(n, sz)
    elif c == "?":  # by-value return modifier: "?A" + type
      self.take()
      t = self.ctype()
    elif c in "PQRS":
      if self.peek() == "6":
        self.pos += 1
        cc = CALLCONV[self.take()]
        ret = self.ctype()
        params = self.params()
        if self.peek() == "Z":
          self.pos += 1
        t = Ctype(f"{ret.text} ({cc}*)({', '.join(p.text for p in params)})", 4)
      else:
        self.take()  # cv qualifier
        inner = self.ctype()
        t = Ctype(inner.text + " *", 4)
    elif c in "AB":
      self.take()
      inner = self.ctype()
      t = Ctype(inner.text + " &", 4)
    elif c in "VUT":
      kind = {"V": "class", "U": "struct", "T": "union"}[c]
      parts = self.qualified()
      t = Ctype(f"{kind} {'::'.join(reversed(parts))}", None)
    elif c == "W":
      self.take()  # enum underlying-type digit
      parts = self.qualified()
      t = Ctype(f"enum {'::'.join(reversed(parts))}", 4)
    elif c == "Y":  # array: rank, dims, element
      rank = int(self.take()) + 1
      for _ in range(rank):
        while self.take() != "@" and self.peek() not in ("", "@"):
          pass
      inner = self.ctype()
      t = Ctype(inner.text + "[]", None)
    else:
      raise ValueError(f"unknown type code {c!r} at {start}")
    if top and self.pos - start > 1:
      self.types.append(t)
    return t

  def params(self) -> List[Ctype]:
    out: List[Ctype] = []
    if self.peek() == "X":
      self.pos += 1
      return out
    while self.peek() not in ("@", "Z", ""):
      out.append(self.ctype(top=True))
    if self.peek() == "@":
      self.pos += 1
    return out


def decode_cxx(raw: str) -> Decoded:
  """Decodes a '?'-prefixed MSVC name. Returns ok=False on anything unusual."""
  d = Decoded(raw, "cxx", raw, ok=False)
  try:
    p = _Parser(raw, 1)
    special = ""
    if raw.startswith("??"):
      p.pos = 2
      if raw[2:4] == "_7":  # vftable: ??_7Class@@6B@
        p.pos = 4
        parts = p.qualified()
        d.scope, d.name, d.kind = parts, "::".join(reversed(parts)), "vftable"
        d.ok = True
        return d
      if raw[2] == "_":
        d.error = "special data name"
        return d
      special = {"0": "ctor", "1": "dtor", "4": "operator=", "A": "operator[]",
                 "C": "operator->", "D": "operator*", "E": "operator++",
                 "F": "operator--", "G": "operator-", "H": "operator+",
                 "I": "operator&", "M": "operator<", "N": "operator<=",
                 "O": "operator>", "P": "operator>=", "8": "operator==",
                 "9": "operator!=", "R": "operator()", "2": "operator new",
                 "3": "operator delete"}.get(raw[2], "")
      if not special:
        d.error = f"unsupported special name ??{raw[2]}"
        return d
      p.pos = 3
      scope = p.qualified()
      name = special
    else:
      first = p.fragment()
      scope = p.qualified()
      name = first
    d.scope, d.name = scope, "::".join(list(reversed(scope)) + [name])
    if special in ("ctor", "dtor"):
      d.name = "::".join(reversed(scope)) + "::" + (
          scope[0] if special == "ctor" else "~" + scope[0])
    kind = p.take()
    if kind == "Y":  # global function
      d.convention = CALLCONV[p.take()]
    elif kind in "ABCDEFGHIJKLMNOPQRSTUV":
      d.member = True
      static = kind in "CDKLST"
      if not static:
        p.take()  # this-pointer cv qualifier
      d.convention = CALLCONV[p.take()]
    elif kind in "012345":  # static data member / global variable
      d.kind, d.ok = "data", True
      return d
    else:
      d.error = f"unsupported encoding {kind!r}"
      return d
    if p.peek() == "@":  # constructors/destructors: no return type
      p.pos += 1
      d.ret = ""
    else:
      d.ret = p.ctype().text
    d.params = p.params()
    sizes = [x.size for x in d.params]
    d.arg_bytes = None if None in sizes else sum(sizes)  # type: ignore
    if d.member and d.convention == "thiscall":
      pass  # `this` travels in ECX, outside the stack-argument area
    d.ok = True
  except (ValueError, IndexError, KeyError) as exc:
    d.ok, d.error = False, str(exc) or exc.__class__.__name__
  return d


def decode(raw: str) -> Decoded:
  """Decodes any export name."""
  return decode_cxx(raw) if raw.startswith("?") else decode_c(raw)


def signature_text(d: Decoded) -> str:
  """Human-readable one-line signature for a decoded C++ name."""
  if not d.ok or d.kind != "cxx":
    return d.name
  args = ", ".join(p.text for p in d.params) or "void"
  return f"{d.ret + ' ' if d.ret else ''}{d.convention} {d.name}({args})"
