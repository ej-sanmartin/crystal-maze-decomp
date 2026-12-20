"""Static checks of CMRNative.app: architecture, dependencies, rpaths,
embedded paths, signature and the absence of x86 execution machinery."""
import os
import re
import subprocess

from bundle import deps, rpaths, SYSTEM


def _out(cmd):
  return subprocess.run(cmd, capture_output=True, text=True).stdout


def check_macho(path, frameworks, is_exe, problems):
  """One Mach-O file: arm64 only, closed dependencies, relocatable rpaths."""
  archs = _out(["lipo", "-archs", path]).strip()
  if archs != "arm64":
    problems.append(f"{os.path.basename(path)}: architectures '{archs}'")
  for dep in deps(path):
    if dep.startswith(SYSTEM):
      continue
    ok = dep.startswith("@rpath/") and os.path.exists(
        os.path.join(frameworks, dep[7:]))
    if not ok:
      problems.append(f"{os.path.basename(path)}: dependency {dep} not bundled")
  want = ["@executable_path/../Frameworks"] if is_exe else ["@loader_path"]
  if rpaths(path) != want:
    problems.append(f"{os.path.basename(path)}: rpaths {rpaths(path)}")


def embedded_paths(path):
  """Developer-specific absolute paths in the strings of `path`."""
  text = _out(["strings", "-a", path])
  return sorted(set(re.findall(r"/Users/[^\s\"']+", text)))


def verify_app(app, exe):
  problems, notes = [], []
  if not os.path.exists(exe):
    print("not built:", app)
    return 1
  fw = os.path.join(app, "Contents/Frameworks")
  libs = sorted(os.path.join(fw, f) for f in os.listdir(fw) if f.endswith(".dylib"))
  print(_out(["file", exe]).strip())
  check_macho(exe, fw, True, problems)
  for lib in libs:
    check_macho(lib, fw, False, problems)
  notes.append(f"{len(libs)} bundled libraries, all arm64")
  for path in [exe] + [l for l in libs if "librecomp_" in l]:
    found = embedded_paths(path)
    if found:
      problems.append(f"{os.path.basename(path)}: embeds {found[0]}"
                      f"{' (+%d more)' % (len(found) - 1) if len(found) > 1 else ''}")
  sig = subprocess.run(["codesign", "--verify", "--deep", "--strict", app],
                       capture_output=True, text=True)
  if sig.returncode:
    problems.append("codesign: " + sig.stderr.strip())
  ents = _out(["codesign", "-d", "--entitlements", "-", exe])
  if "allow-jit" in ents or "allow-unsigned-executable-memory" in ents:
    problems.append("entitlements permit JIT / unsigned executable memory")
  if subprocess.run(["plutil", "-lint", os.path.join(app, "Contents/Info.plist")],
                    capture_output=True).returncode:
    problems.append("Info.plist is not valid")
  info = _out([exe, "--version"]).strip()
  notes.append("--version: " + info)
  if "native arm64" not in info:
    problems.append("the process does not report a native arm64 run")
  names = " ".join(os.listdir(fw)).lower()
  if any(w in names for w in ("wine", "unicorn", "rosetta", "qemu")):
    problems.append("an emulator library is bundled")
  for n in notes:
    print("  ok:", n)
  for p in problems:
    print("  FAIL:", p)
  print("verify:", "FAILED" if problems else "all checks passed")
  return 1 if problems else 0
