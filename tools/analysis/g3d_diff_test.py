#!/usr/bin/env python3
"""Differential behavior test: public Genesis3D C vs a binary's export.

For each public Math prototype whose export has a matching ABI, call the
public C function (built natively with clang, via ctypes) and the DLL's
function (emulated with tools/analysis/pe_call_emu.py) on the same
deterministic random inputs, then compare return value and every byte of
every buffer argument. A name match proves nothing about behavior; this tool
produces the evidence.

Status per function:
  identical   all trials bit-identical
  close       every difference is within --tol (scaled absolute error;
              ulp counts are meaningless near cancellation)
  pad-lane    only words 3, 7, 11... differ (16-byte padded vector layout)
  different   a larger or non-float difference
  emu-fault   the emulated call faulted (import call, bad access, ...)
  skipped     parameter shapes this tool does not model (reason given)

Needs `unicorn`; run outside the agent sandbox. Usage:
  g3d_diff_test.py <genesis-tree> <wdengine.dll> [--trials N] [--layout public|padded4]
  [--out FILE]
"""

from __future__ import annotations

import argparse
import collections
import ctypes
import random
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent / "binary_inspection"))

import g3d_headers  # noqa: E402
from g3d_args import classify_param, make_args, near, ret_kind  # noqa: E402
from msvc_names import decode  # noqa: E402
from pe_call_emu import Arg, PeEmu  # noqa: E402

BUF = 128
SOURCES = ["VEC3D.C", "Xform3d.c", "quatern.c", "Box.c", "ExtBox.c"]
CFLAGS = ["-O1", "-ffp-contract=off", "-DNDEBUG", "-D_fastcall=",
          "-D__fastcall=", "-D_declspec(x)=", "-fPIC"]


def strip_function(src: str, name: str) -> str:
  """Removes the definition of `name` (used for MSVC inline-asm bodies)."""
  m = re.search(r"GENESISAPI[^\n]*\b" + name + r"\s*\(", src)
  if not m:
    return src
  start = src.rfind("\n", 0, m.start()) + 1
  i = src.index("{", m.end())
  depth = 0
  while True:
    depth += {"{": 1, "}": -1}.get(src[i], 0)
    i += 1
    if depth == 0:
      return src[:start] + src[i:]


# Layout hypotheses applied to *copies* of the public headers.
LAYOUTS = {
    "public": [],
    # geVec3d padded to 16 bytes; geXForm3d rows padded to 4 floats.
    "padded4": [
        ("VEC3D.H", "geFloat X, Y, Z;\n} geVec3d;",
         "geFloat X, Y, Z, Pad;\n} geVec3d;"),
        ("XFORM3D.H",
         "geFloat AX,AY,AZ;", "geFloat AX,AY,AZ,AW;"),
        ("XFORM3D.H", "geFloat BX,BY,BZ;", "geFloat BX,BY,BZ,BW;"),
        ("XFORM3D.H", "geFloat CX,CY,CZ;", "geFloat CX,CY,CZ,CW;"),
    ],
}


def build_host_lib(tree: Path, out_dir: Path, layout: str) -> ctypes.CDLL:
  """Compiles the public Math sources (patched copies) into a dylib."""
  work = out_dir / layout
  if work.exists():
    shutil.rmtree(work)
  shutil.copytree(tree / "Math", work / "Math")
  for hdr, old, new in LAYOUTS[layout]:
    path = work / "Math" / hdr
    text = path.read_text(errors="replace")
    if old not in text:
      raise SystemExit(f"layout patch target not found in {hdr}: {old!r}")
    path.write_text(text.replace(old, new))
  objs = []
  for f in SOURCES:
    text = (work / "Math" / f).read_text(errors="replace")
    text = strip_function(text, "geXForm3d_TransformArray")
    src = work / f.lower().replace(".c", "_p.c")
    src.write_text(text)
    obj = work / (src.stem + ".o")
    subprocess.run(["clang", "-c", *CFLAGS, f"-I{work}/Math", f"-I{tree}",
                    f"-I{tree}/Support", str(src), "-o", str(obj)],
                   check=True, capture_output=True)
    objs.append(str(obj))
  lib = work / "g3d_math.dylib"
  subprocess.run(["clang", "-dynamiclib", "-undefined", "dynamic_lookup",
                  *objs, "-o", str(lib)], check=True, capture_output=True)
  return ctypes.CDLL(str(lib))


def test_one(proto, host_fn, emu, addr, trials: int, tol: float,
             layout: str) -> dict:
  params = [classify_param(p) for p in proto.params]
  rk = ret_kind(proto.ret)
  if None in params or rk is None:
    return {"status": "skipped", "note": "unsupported parameter/return shape"}
  if re.search(r"Array|Callback|CB\b", proto.name):
    return {"status": "skipped", "note": "array/callback semantics"}
  kinds = [k for k, _ in params]
  host_fn.argtypes = [t for _, t in params]
  host_fn.restype = rk[1]
  rng = random.Random(proto.name)
  exact, bad_words, bad_ret = 0, set(), False
  for _ in range(trials):
    exact_all = True
    vals = make_args(rng, proto.params, layout)
    hb = [ctypes.create_string_buffer(v, BUF) if k == "buf" else v
          for k, v in zip(kinds, vals)]
    hargs = [ctypes.addressof(x) if k == "buf" else x
             for k, x in zip(kinds, hb)]
    hret = host_fn(*hargs)
    r = emu.call(addr, "fastcall", [Arg(k, v) for k, v in zip(kinds, vals)],
                 ret="f" if rk[0] == "f" else "i")
    if r.fault:
      return {"status": "emu-fault", "note": r.fault}
    bad_int = False
    bi = 0
    for k, x in zip(kinds, hb):
      if k != "buf":
        continue
      hbytes, ebytes = bytes(x.raw), r.bufs[bi]
      bi += 1
      hv = struct.unpack("<32f", hbytes)
      ev = struct.unpack("<32f", ebytes)
      for w in range(32):
        if hbytes[4 * w:4 * w + 4] != ebytes[4 * w:4 * w + 4]:
          exact_all = False
          if not near(hv[w], ev[w], tol):
            bad_words.add(w)
    if rk[0] == "i" and (hret or 0) & 0xFFFFFFFF != r.eax:
      bad_int = True
    if rk[0] == "f" and not near(hret, r.st0, tol):
      bad_int = True
    if rk[0] == "f" and struct.pack("<f", hret) != struct.pack("<f", r.st0):
      exact_all = False
    if bad_int:
      bad_ret = True
    exact += exact_all and not bad_int
  if bad_ret or (bad_words and any(w % 4 != 3 for w in bad_words)):
    status = "different"
  elif bad_words:
    status = "pad-lane"
  else:
    status = "identical" if exact == trials else "close"
  return {"status": status, "exact_trials": exact, "trials": trials,
          "note": ("bad_ret " if bad_ret else "") +
                  "words=" + ",".join(map(str, sorted(bad_words)))}


def main(argv=None) -> int:
  ap = argparse.ArgumentParser(description=__doc__)
  ap.add_argument("tree")
  ap.add_argument("dll")
  ap.add_argument("--trials", type=int, default=40)
  ap.add_argument("--tol", type=float, default=2e-5)
  ap.add_argument("--layout", choices=sorted(LAYOUTS), default="public")
  ap.add_argument("--out", default=None)
  a = ap.parse_args(argv)
  tree = Path(a.tree)
  out = a.out or f"local/analysis/g3d_compare/diff_{a.layout}.tsv"
  lib = build_host_lib(tree, Path("local/third_party/g3d_math_build"),
                       a.layout)
  emu = PeEmu(a.dll)
  exports = {}
  for raw in emu.exports:
    d = decode(raw)
    if d.kind == "c-fastcall":
      exports[d.name] = (raw, d)
  rows, counts = [], collections.Counter()
  for p in g3d_headers.parse_tree(a.tree):
    if not p.header.replace("\\", "/").startswith("Math/") or p.name not in exports:
      continue
    raw, d = exports[p.name]
    if p.arg_bytes is not None and p.arg_bytes != d.arg_bytes:
      continue  # ABI differs: not comparable by construction
    try:
      host_fn = getattr(lib, p.name)
    except AttributeError:
      rows.append((p.name, {"status": "skipped", "note": "not built on host"}))
      counts["skipped"] += 1
      continue
    res = test_one(p, host_fn, emu, emu.addr(raw), a.trials, a.tol, a.layout)
    rows.append((p.name, res))
    counts[res["status"]] += 1
  Path(out).parent.mkdir(parents=True, exist_ok=True)
  with open(out, "w") as f:
    f.write("function\tstatus\texact_trials\ttrials\tnote\n")
    for name, r in sorted(rows):
      f.write(f"{name}\t{r['status']}\t"
              f"{r.get('exact_trials', '')}\t{r.get('trials', '')}\t"
              f"{r.get('note', '')}\n")
  print(dict(counts))
  for name, r in sorted(rows):
    if r["status"] != "identical":
      print(f"  {name:36} {r['status']:10} {r.get('note', '')[:60]}")
  return 0


if __name__ == "__main__":
  sys.exit(main())
