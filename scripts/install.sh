#!/usr/bin/env bash
# User-space build, test, and install script for Keel (龙骨).
# Installs ~/.local/bin/keel, desktop entry, SVG icon, bundled AI agent skill,
# and optional Omarchy 4.5 bar plugin (io.github.fieldnote-ops.keel).
# Never modifies /usr/share/omarchy or system files.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PREFIX="${HOME}/.local"
PLUGIN_ID="io.github.fieldnote-ops.keel"
INSTALL_PLUGIN=1
ENABLE_BAR=1
SKIP_TESTS=0

usage() {
  cat <<USAGE
Usage: $(basename "$0") [options]

Options:
  --prefix <dir>   Install prefix (default: ~/.local)
  --no-plugin      Skip installing the Omarchy Shell bar plugin
  --no-bar         Install plugin files without auto-enabling it on the bar
  --skip-tests     Skip offscreen ctest gate (not recommended)
  -h, --help       Show this help
USAGE
}

while (( $# > 0 )); do
  case "$1" in
    --prefix)     PREFIX="$2"; shift 2 ;;
    --no-plugin)  INSTALL_PLUGIN=0; shift ;;
    --no-bar)     ENABLE_BAR=0; shift ;;
    --skip-tests) SKIP_TESTS=1; shift ;;
    -h|--help)    usage; exit 0 ;;
    *)            echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
  esac
done

for cmd in cmake pkg-config; do
  if ! command -v "$cmd" >/dev/null 2>&1; then
    echo "Missing required build tool: $cmd" >&2
    exit 1
  fi
done

echo "==> Building Keel (Release)..."
BUILD_DIR="$("${ROOT_DIR}/bin/build" | tail -n1)"

if (( SKIP_TESTS == 0 )); then
  echo "==> Running offscreen unit & UI test suite..."
  QT_QPA_PLATFORM=offscreen QT_FORCE_STDERR_LOGGING=1 \
    ctest --test-dir "$BUILD_DIR" --output-on-failure --no-tests=error
fi

echo "==> Installing Keel to ${PREFIX}..."
cmake --install "$BUILD_DIR" --prefix "$PREFIX" >/dev/null
"${PREFIX}/bin/keel" skill install || true
if command -v update-desktop-database >/dev/null 2>&1; then
  update-desktop-database "${PREFIX}/share/applications" 2>/dev/null || true
fi

if (( INSTALL_PLUGIN == 1 )); then
  PLUGIN_DIR="${HOME}/.config/omarchy/plugins/${PLUGIN_ID}"
  echo "==> Installing Omarchy Shell bar plugin (${PLUGIN_ID})..."
  mkdir -p "$PLUGIN_DIR"
  cp -a "${ROOT_DIR}/plugin/." "${PLUGIN_DIR}/"
  if command -v omarchy >/dev/null 2>&1; then
    omarchy plugin validate "$PLUGIN_DIR"
    if command -v omarchy-shell >/dev/null 2>&1; then
      omarchy-shell shell rescanPlugins >/dev/null 2>&1 || true
    fi
    if (( ENABLE_BAR == 1 )); then
      omarchy plugin enable "$PLUGIN_ID" >/dev/null 2>&1 || true
    fi
  fi
fi

echo "==> Keel installed cleanly."
"${PREFIX}/bin/keel" --version
"${PREFIX}/bin/keel" status
