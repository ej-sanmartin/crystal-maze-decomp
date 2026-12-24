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
  Contents/Resources/AppIcon.icns    Lily's head, from your game copy

Usage: cmr_app.py [--out DIR]   (after cmr_game.py stage and build)
"""
import argparse
import os
import plistlib
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bundle  # noqa: E402
import cmr_game as G  # noqa: E402

NAME = "Crystal Maze"
EXE = "CrystalMaze"
IDENTIFIER = "dev.cmr.crystalmaze"
SAVES = os.path.expanduser("~/Library/Application Support/cmrgame")
# The original shortcut icon: Lily's head, 48x48. Read from the user's copy
# at build time; never committed. Windows and Linux packages should use the
# same file.
ICON_NAMES = ("crystalmaze.ico", "Crystal Maze.ico")


def icon_source(game_dir):
  """Returns the Lily-head icon in `game_dir`, or exits if it is missing."""
  for name in ICON_NAMES:
    path = os.path.join(game_dir, name)
    if os.path.isfile(path):
      return path
  sys.exit(f"Lily icon missing in {game_dir}: " + " or ".join(ICON_NAMES))


def scale_nearest(src, dst, px):
  """Writes `src` to `dst` as a `px` by `px` PNG, without smoothing."""
  script = """
import AppKit
let src = CommandLine.arguments[1]
let dst = CommandLine.arguments[2]
let px = Int(CommandLine.arguments[3])!
guard let img = NSImage(contentsOfFile: src) else { exit(1) }
guard let rep = NSBitmapImageRep(
    bitmapDataPlanes: nil, pixelsWide: px, pixelsHigh: px,
    bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
    colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)
else { exit(1) }
NSGraphicsContext.saveGraphicsState()
NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: rep)
NSGraphicsContext.current?.imageInterpolation = .none
img.draw(in: NSRect(x: 0, y: 0, width: px, height: px),
         from: .zero, operation: .copy, fraction: 1)
NSGraphicsContext.restoreGraphicsState()
guard let data = rep.representation(using: .png, properties: [:])
else { exit(1) }
try data.write(to: URL(fileURLWithPath: dst))
"""
  bundle.run(["swift", "-e", script, src, dst, str(px)])


def make_icon(path, game_dir):
  """Writes the .icns file at `path` from the icon in `game_dir`."""
  with tempfile.TemporaryDirectory() as tmp:
    master = os.path.join(tmp, "master.png")
    bundle.run(["sips", "-s", "format", "png", icon_source(game_dir),
                "--out", master])
    iconset = os.path.join(tmp, "AppIcon.iconset")
    os.mkdir(iconset)
    for points in (16, 32, 128, 256, 512):
      for scale, suffix in ((1, ""), (2, "@2x")):
        px = points * scale
        scale_nearest(master, os.path.join(
            iconset, f"icon_{points}x{points}{suffix}.png"), px)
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
  make_icon(os.path.join(res, "AppIcon.icns"), G.COPY)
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
