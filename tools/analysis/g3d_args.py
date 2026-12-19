"""Argument modelling for g3d_diff_test.py: parameter classification and
deterministic, precondition-respecting random inputs.

Public Genesis3D code asserts on invalid inputs (boxes with Min > Max,
non-unit quaternions, non-orthonormal transforms), so `const` struct
pointers get valid values and everything else gets plain random floats.
"""

from __future__ import annotations

import ctypes
import random
import re
import struct


def classify_param(p: str):
  """Returns (kind, ctype) for one parameter or None if unsupported."""
  if "(" in p or "..." in p or "char" in p and "*" in p:
    return None
  if "*" in p:
    return "buf", ctypes.c_void_p
  if re.search(r"\bgeDouble\b|\bdouble\b", p):
    return "d", ctypes.c_double
  if re.search(r"\bgeFloat\b|\bfloat\b", p):
    return "f", ctypes.c_float
  if re.search(r"\b(int|int32|uint32|geBoolean|long|uint|int16|uint16|"
               r"uint8|int8|char|unsigned)\b", p):
    return "i", ctypes.c_int32
  return None


def ret_kind(ret: str):
  r = ret.strip()
  if r == "void":
    return "v", None
  if "*" in r:
    return "p", ctypes.c_void_p
  if re.search(r"\bgeFloat\b|\bfloat\b", r):
    return "f", ctypes.c_float
  if re.search(r"\b(int|int32|uint32|geBoolean|long|uint|uint8|int8)\b", r):
    return "i", ctypes.c_int32
  return None


def near(a: float, b: float, tol: float) -> bool:
  """True if two float32 values agree within a scaled absolute error."""
  if a != a and b != b:
    return True
  return abs(a - b) <= tol * max(1.0, abs(a), abs(b))


def _unit(rng: random.Random, n: int):
  v = [rng.uniform(-1, 1) for _ in range(n)]
  m = sum(x * x for x in v) ** 0.5 or 1.0
  return [x / m for x in v]


def domain_buf(rng: random.Random, param: str, layout: str):
  """Valid input for a `const` struct pointer (public code asserts these)."""
  pad = 4 if layout == "padded4" else 3  # floats per vector / matrix row
  w = [rng.uniform(-4, 4) for _ in range(32)]
  if "geExtBox" in param:
    lo = [rng.uniform(-4, 0) for _ in range(3)]
    w[0:3] = lo
    hi = [x + rng.uniform(0.1, 4) for x in lo]
    w[pad:pad + 3] = hi
  elif "geQuaternion" in param:
    w[0:4] = _unit(rng, 4)
  elif "geXForm3d" in param:
    a = _unit(rng, 3)
    t = [rng.uniform(-1, 1) for _ in range(3)]
    t = [x - sum(p * q for p, q in zip(t, a)) * y for x, y in zip(t, a)]
    m = sum(x * x for x in t) ** 0.5 or 1.0
    b = [x / m for x in t]
    c = [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
         a[0] * b[1] - a[1] * b[0]]
    for row, vec in enumerate((a, b, c)):
      w[row * pad:row * pad + 3] = vec
    w[3 * pad:3 * pad + 3] = [rng.uniform(-4, 4) for _ in range(3)]
  else:
    return None
  return struct.pack("<32f", *w)


def make_args(rng: random.Random, params, layout: str):
  vals = []
  for text, (k, _) in zip(params, [classify_param(p) for p in params]):
    if k == "buf":
      dom = domain_buf(rng, text, layout) if "const" in text else None
      vals.append(dom or struct.pack(
          "<32f", *[rng.uniform(-4, 4) for _ in range(32)]))
    elif k == "i":
      vals.append(rng.randint(0, 2))
    elif k == "f":
      vals.append(struct.unpack("<f", struct.pack("<f", rng.uniform(-4, 4)))[0])
    else:
      vals.append(rng.uniform(-4, 4))
  return vals
