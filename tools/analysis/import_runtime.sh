#!/usr/bin/env bash
# Imports the WildTangent runtime DLLs and helper DLLs into the Ghidra project.
# Skips wtap.dll on purpose: it is a protection layer and out of scope.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
GAME="$ROOT/local/original/Crystal Maze"
for dll in WebDriver/webdriver.dll WebDriver/wdengine.dll \
    WebDriver/actorobject.dll WebDriver/ObjectBundle.dll WebDriver/Sound.dll \
    WebDriver/dx5drv.dll WebDriver/dx7drv.dll SaveFileDLL.dll; do
  echo "== $dll"
  "$ROOT/tools/analysis/ghidra.sh" import "$GAME/$dll" 2>&1 | \
    grep -E "ERROR|REPORT: (Import|Analysis)|WARN.*(language|Unable)" | cut -c1-200
done
