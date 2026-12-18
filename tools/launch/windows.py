"""Windows x86-64 launch path (untested on real Windows hardware).

Maze.exe is a 32-bit PE and runs natively through WoW64. The only missing
piece is the WebDriver COM registration the official installer would
create. We emit a .reg file for the user to review and import; we never run
the installers.
"""

import ntpath
import os
import subprocess

import manifest


def regfile_text(install_root: str) -> str:
  """Returns a .reg file registering the WebDriver COM server per-user.

  Uses HKCU\\Software\\Classes\\WOW6432Node so no administrator rights are
  needed and the 32-bit view is targeted.

  Args:
    install_root: absolute Windows path of the install directory.
  """
  dll = ntpath.join(install_root, *manifest.WEBDRIVER_DLL.split("/"))
  dll = dll.replace("\\", "\\\\")
  key = ("HKEY_CURRENT_USER\\Software\\Classes\\WOW6432Node\\CLSID\\"
         f"{manifest.WEBDRIVER_CLSID}\\InprocServer32")
  return ("Windows Registry Editor Version 5.00\r\n\r\n"
          f"[{key}]\r\n"
          f"@=\"{dll}\"\r\n"
          f"\"ThreadingModel\"=\"{manifest.WEBDRIVER_THREADING}\"\r\n")


def launch(install_root: str) -> int:
  """Starts the unmodified Maze.exe from its own directory.

  Returns:
    The process return code.
  """
  exe = os.path.join(install_root, "Maze.exe")
  return subprocess.call([exe], cwd=install_root)
