#!/usr/bin/env bash
#
# build.sh -- run west build to compile the RTL87X3G application.
#
# Matches applications/.vscode/tasks.json:
#   - Normal incremental build: west build -b rtl87x3g_evb
#   - Forced full rebuild: west build -b rtl87x3g_evb -p
#
# Usage:
#   scripts/build.sh           # incremental build (default)
#   scripts/build.sh -p        # full rebuild (pristine)
#   BOARD=rtl87x3g_evb scripts/build.sh
#   DRY=1 scripts/build.sh     # only print the command to run, do not build
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# This branch serves two layouts: <workspace>/applications/scripts (app root is
# the parent of scripts/) and <workspace>/scripts (app root is applications/).
if [ -f "$REPO_ROOT/CMakeLists.txt" ]; then
  APP_ROOT="$REPO_ROOT"
elif [ -f "$REPO_ROOT/applications/CMakeLists.txt" ]; then
  APP_ROOT="$REPO_ROOT/applications"
else
  APP_ROOT="$REPO_ROOT"
fi

BOARD="${BOARD:-rtl87x3g_evb}"
PRISTINE=""

# Parse arguments: -p or --pristine triggers a full rebuild
for arg in "$@"; do
  case "$arg" in
    -p|--pristine) PRISTINE="-p" ;;
    *) echo "[build] 未知参数: $arg" >&2; exit 1 ;;
  esac
done

echo "[build] board = $BOARD${PRISTINE:+   mode = pristine}"

[ -d "$APP_ROOT" ] || { echo "[build] application directory not found: $APP_ROOT" >&2; exit 1; }
cd "$(realpath "$APP_ROOT")"

set -- west build -b "$BOARD" $PRISTINE

if [ "${DRY:-0}" = "1" ]; then
  printf '[build][dry-run] '; printf '%q ' "$@"; echo
  exit 0
fi

exec "$@"
