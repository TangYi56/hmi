#!/usr/bin/env bash
#
# build.sh -- run west build to compile the RTL87X3G application.
#
# Matches applications/.vscode/tasks.json:
#   - Normal incremental build: west build -b rtl87x3g_evb
#   - Forced full rebuild: west build -b rtl87x3g_evb -p
#
# The UI root is selected by honeygui-designer-target.json at the workspace
# root and passed to CMake as HONEYGUI_UI_DIR.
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
WS_ROOT="$(cd "$APP_ROOT/.." && pwd)"

BOARD="${BOARD:-rtl87x3g_evb}"
PRISTINE=""

# Parse arguments: -p or --pristine triggers a full rebuild
for arg in "$@"; do
  case "$arg" in
    -p|--pristine) PRISTINE="-p" ;;
    *) echo "[build] 未知参数: $arg" >&2; exit 1 ;;
  esac
done

PY=""
if command -v python3 >/dev/null 2>&1; then
  PY=python3
elif command -v python >/dev/null 2>&1; then
  PY=python
fi

HONEYGUI_CONFIG=""
if [ -n "${HONEYGUI_BUILD_UI_DIR:-}" ]; then
  HONEYGUI_UI_DIR="$HONEYGUI_BUILD_UI_DIR"
elif [ -f "$WS_ROOT/honeygui-designer-target.json" ] && [ -f "$WS_ROOT/ui/tools/release-kit/honeygui_target.py" ]; then
  [ -n "$PY" ] || { echo "[build] Python not found; needed to read honeygui-designer-target.json" >&2; exit 1; }
  # stderr 有 sync 日志；stdout 为 KEY=VAL
  eval "$("$PY" "$WS_ROOT/ui/tools/release-kit/honeygui_target.py" apply --format sh)"
  : "${HONEYGUI_UI_DIR:?failed to resolve honeygui-designer-target.json}"
else
  HONEYGUI_UI_DIR="ui"
fi

if [ -n "$PY" ] && [ -f "$WS_ROOT/ui/tools/release-kit/check_view_lifecycle.py" ]; then
  "$PY" "$WS_ROOT/ui/tools/release-kit/check_view_lifecycle.py" "$WS_ROOT/$HONEYGUI_UI_DIR"
fi

if [[ -f "$APP_ROOT/build/CMakeCache.txt" ]]; then
  if ! grep -qx "HONEYGUI_UI_DIR:STRING=${HONEYGUI_UI_DIR}" "$APP_ROOT/build/CMakeCache.txt"; then
    echo "[build] HONEYGUI_UI_DIR changed -> forcing pristine rebuild"
    PRISTINE="-p"
  fi
fi

echo "[build] board = $BOARD${PRISTINE:+   mode = pristine}   UI = $HONEYGUI_UI_DIR"
echo "[build] config = $HONEYGUI_CONFIG"

[ -d "$APP_ROOT" ] || { echo "[build] application directory not found: $APP_ROOT" >&2; exit 1; }
cd "$(realpath "$APP_ROOT")"

set -- west build -b "$BOARD" $PRISTINE -- -DHONEYGUI_UI_DIR="$HONEYGUI_UI_DIR"
# Optional per-UI Kconfig fragment (e.g. widgets only that UI needs).
UI_CONF="$WS_ROOT/$HONEYGUI_UI_DIR/firmware.conf"
if [ -f "$UI_CONF" ]; then
  echo "[build] UI Kconfig fragment = $UI_CONF"
  set -- "$@" -DEXTRA_CONF_FILE="$UI_CONF"
fi
# Optional per-UI devicetree overlay (appended after board default overlay).
UI_OVERLAY="$WS_ROOT/$HONEYGUI_UI_DIR/firmware.overlay"
if [ -f "$UI_OVERLAY" ]; then
  echo "[build] UI DTC overlay = $UI_OVERLAY"
  set -- "$@" -DEXTRA_DTC_OVERLAY_FILE="$UI_OVERLAY"
fi

if [ "${DRY:-0}" = "1" ]; then
  printf '[build][dry-run] '; printf '%q ' "$@"; echo
  exit 0
fi

exec "$@"
