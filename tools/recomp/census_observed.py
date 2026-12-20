"""Dynamic evidence for the census: what a Wine trace shows the game calling.

Reads a WINEDEBUG trace (channels ddraw, dsound, winmm, dinput, loaddll)
with ripgrep and maps Wine's internal function names to the HLE names of
x86recomp ("d3d_device7_SetTransform" -> "IDirect3DDevice7::SetTransform").
Records call counts and the line number of the first call, so initialization
calls can be told from per-frame calls. Only metadata is kept: names, counts
and positions, never trace payloads.

Wine's `+relay` is excluded by the project rules, so kernel32, user32 and
msvcrt calls are NOT observable this way. "Not observed" there means
"unknown", never "unused".
"""
import collections
import json
import os
import re
import subprocess

WINE_PREFIX = [  # (wine function prefix, HLE interface, dll)
    ("d3d_device7_", "IDirect3DDevice7", "ddraw.dll"),
    ("d3d_vertex_buffer7_", "IDirect3DVertexBuffer7", "ddraw.dll"),
    ("ddraw_surface7_", "IDirectDrawSurface7", "ddraw.dll"),
    ("ddraw_surface1_", "IDirectDrawSurface", "ddraw.dll"),
    ("ddraw_clipper_", "IDirectDrawClipper", "ddraw.dll"),
    ("ddraw7_", "IDirectDraw7", "ddraw.dll"),
    ("ddraw1_", "IDirectDraw", "ddraw.dll"),
    ("d3d7_", "IDirect3D7", "ddraw.dll"),
    ("IDirectSoundBufferImpl_", "IDirectSoundBuffer8", "dsound.dll"),
    ("IDirectSoundImpl_", "IDirectSound8", "dsound.dll"),
]
SUFFIX = re.compile(r"_(FPUSetup|FPUPreserve|GL|Inner|1|2|3|4)$")
GLOBALS = {"DirectDrawCreateEx", "DirectDrawCreate", "DirectDrawEnumerateA",
           "DirectDrawEnumerateExA", "DirectSoundCreate", "DirectSoundCreate8",
           "DirectSoundEnumerateW", "DirectSoundEnumerateA"}
LOADDLL = re.compile(r'Loaded L?"([^"]+)"')


def hle_name(channel, fn):
  """Maps a Wine trace function to (dll, 'Iface::Method' or name) or None."""
  if channel == "winmm":
    return "winmm.dll", fn
  if fn in GLOBALS:
    return ("ddraw.dll" if fn.startswith("DirectDraw") else "dsound.dll"), fn
  for pre, iface, dll in WINE_PREFIX:
    if fn.startswith(pre):
      return dll, iface + "::" + SUFFIX.sub("", fn[len(pre):])
  return None


def observe(log, game_exe="Maze.exe"):
  """Streams `log`; returns the observation dict."""
  api = collections.defaultdict(dict)
  unmapped = collections.Counter()
  out = subprocess.run(["rg", "-n", "--no-heading",
                        r"^[0-9a-f]{4}:trace:(ddraw|dsound|winmm|dinput|ole|atl|loaddll):",
                        log], capture_output=True, text=True,
                       errors="replace").stdout
  loads, seen, scene = [], set(), None
  rx = re.compile(r"^(\d+):[0-9a-f]{4}:trace:(\w+):(\w+) ?(.*)")
  for line in out.splitlines():
    m = rx.match(line)
    if not m:
      continue
    n, ch, fn, rest = int(m.group(1)), m.group(2), m.group(3), m.group(4)
    if ch == "loaddll":
      lm = LOADDLL.search(rest)
      if lm:
        mod = lm.group(1).replace("\\\\", "\\").split("\\")[-1].lower()
        if mod not in seen:
          seen.add(mod)
          loads.append([mod, n])
      continue
    h = hle_name(ch, fn)
    if h is None:
      unmapped[f"{ch}:{fn}"] += 1
      continue
    e = api[h[0]].setdefault(h[1], {"count": 0, "first_line": n})
    e["count"] += 1
    if h[1] == "IDirect3DDevice7::BeginScene" and scene is None:
      scene = n
  return {"log": os.path.basename(log), "first_beginscene_line": scene,
          "loads": loads, "api": api,
          "unmapped_top": unmapped.most_common(40)}


if __name__ == "__main__":
  import sys
  r = observe(sys.argv[1])
  json.dump(r, open(sys.argv[2], "w"), indent=1)
  print({d: len(v) for d, v in r["api"].items()}, len(r["loads"]))
