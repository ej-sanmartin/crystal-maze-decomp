"""Turns launch logs into actionable findings (pure text analysis)."""

import re
from typing import List, Tuple

# (regex, severity, message). Order matters only for report order.
SIGNATURES: List[Tuple[str, str, str]] = [
    (r"class \{fa13a9fa-[0-9a-f-]+\} not registered", "error",
     "WebDriver COM class is not registered; run the register step "
     "(webdriver.dll DllRegisterServer is a no-op, see docs)."),
    (r"wow64cpu\.dll\+0x[0-9a-f]+|Unhandled exception: page fault on "
     r"read access to 0x0*2ec5", "error",
     "Wine WoW64 thunk fault under Rosetta; use the CrossOver-derived "
     "engine, not vanilla Wine 11."),
    (r"Bad CPU type in executable", "error",
     "Rosetta 2 is not installed (softwareupdate --install-rosetta)."),
    (r"Wine cannot find the FreeType", "warning",
     "FreeType not found by a Wine process (rpath of the runtime)."),
    (r"GL_INVALID_FRAMEBUFFER_OPERATION|FBO 0 is incomplete", "info",
     "wined3d logged an initial GL framebuffer error; it also appears in "
     "working runs and is harmless on its own."),
    (r"Unhandled page fault on \w+ access to [0-9a-f]+ at address "
     r"([0-9a-f]+)", "error",
     "The game crashed (unhandled page fault); see the address in the "
     "log and docs/OPEN_QUESTIONS.md (credits crash, wdengine.dll)."),
    (r"Failed to load libMoltenVK|Failed to load Wine graphics driver "
     r"supporting Vulkan", "warning",
     "Vulkan path unavailable; wined3d falls back to OpenGL."),
    (r"err:module:import_dll Library (\S+) .*not found", "error",
     "A required DLL could not be loaded: see log for the name."),
    (r"class \{a62fa99e-[0-9a-f-]+\} not registered", "info",
     "Optional WebDriver helper CLSID is absent (believed optional)."),
]


def diagnose(log_text: str) -> List[Tuple[str, str]]:
  """Scans log text for known signatures.

  Args:
    log_text: contents of a Wine/launch log.

  Returns:
    A list of (severity, message) for each signature that matched.
  """
  findings = []
  for pattern, severity, message in SIGNATURES:
    if re.search(pattern, log_text, re.IGNORECASE):
      findings.append((severity, message))
  return findings
