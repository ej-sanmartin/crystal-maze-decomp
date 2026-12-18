#!/usr/bin/env bash
# Headless Ghidra helper. All state lives under local/ghidra (gitignored).
#
# Usage:
#   tools/analysis/ghidra.sh import <binary> [extra analyzeHeadless args]
#   tools/analysis/ghidra.sh export <program-name>
#   tools/analysis/ghidra.sh script <program-name> <Script.java> [args...]
#
# Environment overrides: GHIDRA_HOME, JAVA_HOME, CMR_PROJECT.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
GHIDRA_HOME="${GHIDRA_HOME:-/opt/homebrew/opt/ghidra/libexec}"
# Ghidra 12.x needs JDK 25+.
JAVA_HOME="${JAVA_HOME:-/opt/homebrew/opt/openjdk@25/libexec/openjdk.jdk/Contents/Home}"
export JAVA_HOME
PROJECT_DIR="$ROOT/local/ghidra"
PROJECT="${CMR_PROJECT:-cmr}"
OUT="$ROOT/local/analysis/ghidra_export"
SCRIPTS="$ROOT/tools/analysis/ghidra_scripts"
HEADLESS="$GHIDRA_HOME/support/analyzeHeadless"
# Keep Ghidra's user settings and temp files inside the workspace.
mkdir -p "$PROJECT_DIR/home" "$PROJECT_DIR/tmp" "$OUT"
export _JAVA_OPTIONS="-Duser.home=$PROJECT_DIR/home -Djava.io.tmpdir=$PROJECT_DIR/tmp"

cmd="${1:-}"
shift || true
case "$cmd" in
  import)
    bin="$1"
    shift
    "$HEADLESS" "$PROJECT_DIR" "$PROJECT" -import "$bin" -overwrite \
      -analysisTimeoutPerFile 3000 \
      -scriptPath "$SCRIPTS" -postScript ExportSymbols.java "$OUT" \
      -postScript ExportFunctions.java "$OUT" \
      -postScript ExportStrings.java "$OUT" "$@"
    ;;
  export)
    name="$1"
    "$HEADLESS" "$PROJECT_DIR" "$PROJECT" -process "$name" -noanalysis -readOnly \
      -scriptPath "$SCRIPTS" -postScript ExportSymbols.java "$OUT" \
      -postScript ExportFunctions.java "$OUT" \
      -postScript ExportStrings.java "$OUT"
    ;;
  script)
    name="$1"
    script="$2"
    shift 2
    "$HEADLESS" "$PROJECT_DIR" "$PROJECT" -process "$name" -noanalysis -readOnly \
      -scriptPath "$SCRIPTS" -postScript "$script" "$OUT" "$@"
    ;;
  *)
    sed -n '2,10p' "$0"
    exit 2
    ;;
esac
