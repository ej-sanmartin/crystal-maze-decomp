#!/usr/bin/env python3
"""Assembles "Crystal Maze.app" from the built game host, for private use.

The bundle holds your own game files and the code lifted from them, so it
stays under local/ (gitignored) and must not be shared. It is relocatable:
every non-system dylib is copied inside, and saves go to
~/Library/Application Support/cmrgame, never into the bundle. Saves made
with `cmr_game.py run` are copied there once if it does not exist yet.

  Contents/MacOS/CrystalMaze         the native arm64 host and lifted code
  Contents/Frameworks/*.dylib        runtime, SDL3, ffmpeg and their needs
  Contents/Resources/game/           copy of local/game/root
  Contents/Resources/data/           compatibility data for diagnostics
  Contents/Resources/AppIcon.icns    drawn here (placeholder artwork)

Usage: cmr_app.py [--out DIR]   (after cmr_game.py stage and build)
"""
import argparse
import os
import plistlib
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bundle  # noqa: E402
import cmr_game as G  # noqa: E402

NAME = "Crystal Maze"
EXE = "CrystalMaze"
IDENTIFIER = "dev.cmr.crystalmaze"
SAVES = os.path.expanduser("~/Library/Application Support/cmrgame")


def gem_png(size):
  """A faceted gem on a dark rounded square, as PNG bytes of size x size."""
  rows = []
  for y in range(size):
    v = (y + 0.5) / size - 0.5
    row = bytearray([0])
    for x in range(size):
      u = (x + 0.5) / size - 0.5
      corner = max(abs(u) - 0.28, 0) ** 2 + max(abs(v) - 0.28, 0) ** 2
      if corner > 0.13 ** 2:
        row += bytes((0, 0, 0, 0))
        continue
      # The gem: a hexagon with a lighter table and shaded facets.
      d = max(abs(v) * 1.15, abs(u) * 0.95 + abs(v) * 0.55)
      if d > 0.31:
        color = (22, 26, 58)
      elif d < 0.15:
        color = (150, 232, 255)
      else:
        side = (0 if v < 0 else 2) + (0 if u < 0 else 1)
        color = ((96, 200, 250), (60, 160, 235), (40, 118, 205),
                 (28, 84, 170))[side]
      row += bytes(color) + b"\xff"
    rows.append(bytes(row))

  def chunk(kind, data):
    return (struct.pack(">I", len(data)) + kind + data +
            struct.pack(">I", zlib.crc32(kind + data)))

  return (b"\x89PNG\r\n\x1a\n" +
          chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)) +
          chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) +
          chunk(b"IEND", b""))


def make_icon(path):
  """Writes the .icns file at `path`."""
  with tempfile.TemporaryDirectory() as tmp:
    master = os.path.join(tmp, "master.png")
    with open(master, "wb") as f:
      f.write(gem_png(1024))
    iconset = os.path.join(tmp, "AppIcon.iconset")
    os.mkdir(iconset)
    for points in (16, 32, 128, 256, 512):
      for scale, suffix in ((1, ""), (2, "@2x")):
        px = str(points * scale)
        bundle.run(["sips", "-z", px, px, master, "--out", os.path.join(
            iconset, f"icon_{points}x{points}{suffix}.png")])
    bundle.run(["iconutil", "-c", "icns", iconset, "-o", path])


def import_saves():
  """Copies the saves of development runs to the app's place, once."""
  source = os.path.join(G.GAME, "userdata", "cmrgame")
  if os.path.exists(SAVES) or not os.path.isdir(source):
    print(f"saves: {SAVES} ({'kept' if os.path.exists(SAVES) else 'new'})")
    return
  shutil.copytree(source, SAVES,
                  ignore=shutil.ignore_patterns("crashes", "hangs"))
  print(f"saves: copied {source} to {SAVES}")


def assemble(app):
  """Builds the bundle at `app` (replacing one built here before)."""
  host = os.path.join(G.R.HOST_BUILD, "maze")
  data = os.path.join(G.GAME, "data")
  for need in (host, G.COPY, data):
    if not os.path.exists(need):
      sys.exit(f"{need} missing: run cmr_game.py stage and build")
  if os.path.exists(app):
    with open(os.path.join(app, "Contents", "Info.plist"), "rb") as f:
      if plistlib.load(f).get("CFBundleIdentifier") != IDENTIFIER:
        sys.exit(f"{app} is not a bundle this tool built; not replacing it")
    shutil.rmtree(app)
  contents = os.path.join(app, "Contents")
  res = os.path.join(contents, "Resources")
  frameworks = os.path.join(contents, "Frameworks")
  for d in (os.path.join(contents, "MacOS"), frameworks, res):
    os.makedirs(d)

  libs = bundle.collect(host)
  for name, src in sorted(libs.items()):
    dst = os.path.join(frameworks, name)
    bundle.sync(src, dst, {}, name)
    bundle.fix(dst, name, "@loader_path")
  exe = os.path.join(contents, "MacOS", EXE)
  bundle.sync(host, exe, {}, EXE)
  bundle.fix(exe, None, "@executable_path/../Frameworks")

  shutil.copytree(G.COPY, os.path.join(res, "game"))
  shutil.copytree(data, os.path.join(res, "data"))
  make_icon(os.path.join(res, "AppIcon.icns"))
  with open(os.path.join(res, "BUNDLED_LIBRARIES.txt"), "w") as f:
    f.write("Private local build; not for redistribution (game material, and "
            "ffmpeg's\ndependencies include GPL codecs). Libraries:\n" +
            "".join(f"  {n}\n" for n in sorted(libs)))
  with open(os.path.join(contents, "Info.plist"), "wb") as f:
    plistlib.dump({
        "CFBundleName": NAME, "CFBundleDisplayName": NAME,
        "CFBundleIdentifier": IDENTIFIER, "CFBundleExecutable": EXE,
        "CFBundlePackageType": "APPL", "CFBundleIconFile": "AppIcon",
        "CFBundleShortVersionString": "0.1.0", "CFBundleVersion": "1",
        "LSMinimumSystemVersion": bundle.minos(exe),
        "LSApplicationCategoryType": "public.app-category.arcade-games",
        "NSHighResolutionCapable": True,
    }, f)
  bundle.run(["codesign", "--force", "--sign", "-", "--timestamp=none", app])
  bundle.run(["codesign", "--verify", "--strict", app])
  return libs


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  ap.add_argument("--out", default=os.path.join(G.R.LOCAL, "build/app"),
                  help="directory for the .app (keep it outside git)")
  args = ap.parse_args()
  app = os.path.join(os.path.abspath(args.out), NAME + ".app")
  libs = assemble(app)
  import_saves()
  size = subprocess.run(["du", "-sh", app], capture_output=True,
                        text=True).stdout.split()[0]
  print(f"app: {app} ({size}, {len(libs)} libraries)")
  return 0


if __name__ == "__main__":
  sys.exit(main())
