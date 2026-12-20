#!/usr/bin/env python3
"""Assembles CMRNative.app from a built cmr-native executable.

Copies the executable and every non-system dylib it needs (recursively,
including Homebrew's SDL3/ffmpeg/glslang closure) into the bundle, rewrites
install names to @rpath, sets the only rpath to the bundle's Frameworks
directory, ad-hoc signs everything and extracts dSYMs. Incremental: a stamp
file records what was copied from where, so an unchanged tree is a no-op
apart from verification of the signature.

  Contents/MacOS/cmr-native          the synthetic app
  Contents/MacOS/cmr-native-integ    the integrated app (optional)
  Contents/Frameworks/*.dylib
  Contents/Resources/guest/   synthetic guest PEs (this repo's own fixtures)
  Contents/Resources/guest-integ/   the integrated app's guest
  Contents/Resources/{hle,census}.tsv   compatibility data (see census_data.py)
  Contents/Info.plist

Usage: bundle.py --exe EXE --app APP --guest DIR --data DIR [--config C]
       [--extra-exe EXE --extra-guest DIR]
"""
import argparse
import json
import os
import plistlib
import re
import shutil
import subprocess
import sys

SYSTEM = ("/usr/lib/", "/System/")
NAME = "cmr-native"
EXTRA_NAME = "cmr-native-integ"


def run(cmd, **kw):
  return subprocess.run(cmd, check=True, capture_output=True, text=True, **kw).stdout


def deps(path):
  """Install names `path` links against (not its own id)."""
  out = run(["otool", "-L", path]).splitlines()[1:]
  names = [l.strip().split(" (")[0] for l in out]
  if path.endswith(".dylib") and names:
    ident = run(["otool", "-D", path]).splitlines()
    if len(ident) > 1 and ident[1] in names:
      names.remove(ident[1])
  return names


def rpaths(path):
  out = run(["otool", "-l", path]).splitlines()
  found = []
  for i, line in enumerate(out):
    if "cmd LC_RPATH" in line:
      m = re.search(r"path (.+) \(offset", out[i + 2])
      if m:
        found.append(m.group(1))
  return found


def minos(path):
  out = run(["otool", "-l", path]).splitlines()
  for i, line in enumerate(out):
    if "LC_BUILD_VERSION" in line:
      for l in out[i:i + 8]:
        if l.strip().startswith("minos"):
          return l.split()[1]
  return "13.0"


def resolve(dep, owner, owner_rpaths):
  """Absolute real path of install name `dep` as seen from `owner`."""
  base = os.path.dirname(owner)
  if dep.startswith("@rpath/"):
    for rp in owner_rpaths:
      rp = rp.replace("@loader_path", base).replace("@executable_path", base)
      cand = os.path.join(rp, dep[7:])
      if os.path.exists(cand):
        return os.path.realpath(cand)
    raise SystemExit(f"cannot resolve {dep} for {owner}")
  if dep.startswith(("@loader_path/", "@executable_path/")):
    return os.path.realpath(os.path.join(base, dep.split("/", 1)[1]))
  return os.path.realpath(dep)


def stamp_of(path):
  st = os.stat(path)
  return [os.path.realpath(path), st.st_mtime_ns, st.st_size]


def collect(exe):
  """{install-name basename: source real path} for the dylib closure."""
  found, work = {}, [(exe, rpaths(exe))]
  seen = {os.path.realpath(exe)}
  while work:
    path, rps = work.pop()
    for dep in deps(path):
      if dep.startswith(SYSTEM):
        continue
      src = resolve(dep, path, rps)
      found.setdefault(os.path.basename(dep), src)
      if src not in seen:
        seen.add(src)
        work.append((src, rpaths(src) + rps))
  return found


def fix(path, new_id, rpath):
  """Points `path` at @rpath/<basename> for every non-system dependency."""
  cmd = ["install_name_tool"]
  if new_id:
    cmd += ["-id", "@rpath/" + os.path.basename(new_id)]
  for dep in deps(path):
    if not dep.startswith(SYSTEM + ("@rpath/",)):
      cmd += ["-change", dep, "@rpath/" + os.path.basename(dep)]
  for rp in rpaths(path):
    cmd += ["-delete_rpath", rp]
  cmd += ["-add_rpath", rpath, path]
  run(cmd)
  subprocess.run(["strip", "-S", "-x", path], capture_output=True)  # no OSO paths
  run(["codesign", "--force", "--sign", "-", "--timestamp=none", path])


def sync(src, dst, stamps, key):
  """Copies src to dst unless the stamp says it is current. True if copied."""
  cur = stamp_of(src)
  if os.path.exists(dst) and stamps.get(key) == cur:
    return False
  os.makedirs(os.path.dirname(dst), exist_ok=True)
  if os.path.exists(dst):
    os.chmod(dst, 0o755)
  shutil.copy2(src, dst)
  os.chmod(dst, 0o755)
  stamps[key] = cur
  return True


def dsym(src, outdir):
  os.makedirs(outdir, exist_ok=True)
  dst = os.path.join(outdir, os.path.basename(src) + ".dSYM")
  subprocess.run(["dsymutil", src, "-o", dst], capture_output=True)


def main():
  ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
  ap.add_argument("--exe", required=True)
  ap.add_argument("--app", required=True)
  ap.add_argument("--guest", required=True)
  ap.add_argument("--data", required=True)
  ap.add_argument("--config", default="Release")
  ap.add_argument("--extra-exe", help="second executable (cmr-native-integ)")
  ap.add_argument("--extra-guest", help="its guest files directory")
  a = ap.parse_args()

  contents = os.path.join(a.app, "Contents")
  fw = os.path.join(contents, "Frameworks")
  res = os.path.join(contents, "Resources")
  stamp_path = os.path.join(a.app, "..", ".bundle-stamp-" + a.config + ".json")
  stamps = json.load(open(stamp_path)) if os.path.exists(stamp_path) else {}
  changed = False
  syms = os.path.join(os.path.dirname(os.path.abspath(a.app)), "symbols")

  libs = collect(a.exe)
  if a.extra_exe:
    for name, src in collect(a.extra_exe).items():
      libs.setdefault(name, src)
  for name, src in sorted(libs.items()):
    dst = os.path.join(fw, name)
    if sync(src, dst, stamps, "lib:" + name):
      changed = True
      fix(dst, name, "@loader_path")
      if "librecomp_" in name:
        dsym(src, syms)
  exe_dst = os.path.join(contents, "MacOS", NAME)
  if sync(a.exe, exe_dst, stamps, "exe"):
    changed = True
    dsym(a.exe, syms)
    fix(exe_dst, None, "@executable_path/../Frameworks")

  if a.extra_exe:
    extra_dst = os.path.join(contents, "MacOS", EXTRA_NAME)
    if sync(a.extra_exe, extra_dst, stamps, "extra-exe"):
      changed = True
      dsym(a.extra_exe, syms)
      fix(extra_dst, None, "@executable_path/../Frameworks")

  # Resources: the synthetic guests and the compatibility data.
  guests = [(a.guest, "guest", (".exe", ".dll")), (a.data, "", (".tsv",))]
  if a.extra_guest:
    guests.append((a.extra_guest, "guest-integ", (".exe", ".dll", ".tlb")))
  for src_dir, sub, exts in guests:
    for f in sorted(os.listdir(src_dir)):
      if f.endswith(exts):
        changed |= sync(os.path.join(src_dir, f), os.path.join(res, sub, f),
                        stamps, "res:" + sub + f)
  plist = {
      "CFBundleName": "CMR Native", "CFBundleDisplayName": "CMR Native",
      "CFBundleIdentifier": "dev.cmr.native", "CFBundleExecutable": NAME,
      "CFBundlePackageType": "APPL", "CFBundleShortVersionString": "0.3.0",
      "CFBundleVersion": "3", "LSMinimumSystemVersion": minos(exe_dst),
      "NSHighResolutionCapable": True, "LSApplicationCategoryType":
      "public.app-category.developer-tools",
      "NSHumanReadableCopyright": "Research build; synthetic workload only.",
  }
  plist_path = os.path.join(contents, "Info.plist")
  blob = plistlib.dumps(plist)
  if not os.path.exists(plist_path) or open(plist_path, "rb").read() != blob:
    open(plist_path, "wb").write(blob)
    changed = True
  open(os.path.join(res, "BUNDLED_LIBRARIES.txt"), "w").write(
      "Third-party libraries copied into Contents/Frameworks (local build,\n"
      "not for redistribution: ffmpeg's closure includes GPL codecs):\n" +
      "".join(f"  {n}\n" for n in sorted(libs)))
  verify = subprocess.run(["codesign", "--verify", "--strict", a.app],
                          capture_output=True)
  if changed or verify.returncode:
    run(["codesign", "--force", "--sign", "-", "--timestamp=none", a.app])
  json.dump(stamps, open(stamp_path, "w"), indent=1)
  print(f"bundle: {a.app} ({len(libs)} libraries, "
        f"{'updated' if changed else 'unchanged'})")


if __name__ == "__main__":
  sys.exit(main())
