#!/usr/bin/env bash
# Optional developer helper: sync, build, test, and install Keel over SSH on a remote Omarchy host.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PLUGIN_ID="io.github.fieldnote-ops.keel"
HOST="${OMARCHY_HOST:-}"
REMOTE_BASE="${KEEL_REMOTE_BUILD_DIR:-~/.cache/keel-remote}"
NO_BAR=0

usage() {
  echo "Usage: $(basename "$0") --host <ssh-target> [--remote-dir <path>] [--no-bar]" >&2
}

while (( $# > 0 )); do
  case "$1" in
    --host)       HOST="$2"; shift 2 ;;
    --remote-dir) REMOTE_BASE="$2"; shift 2 ;;
    --no-bar)     NO_BAR=1; shift ;;
    -h|--help)    usage; exit 0 ;;
    *)            usage; exit 2 ;;
  esac
done

if [[ -z "$HOST" ]]; then
  echo "Error: --host <ssh-target> (or OMARCHY_HOST) is required." >&2
  usage
  exit 2
fi

SSH_OPTS=(-o BatchMode=yes -o ConnectTimeout=8)

echo "==> Syncing Keel sources to ${HOST}:${REMOTE_BASE}/src..."
ssh "${SSH_OPTS[@]}" "$HOST" "mkdir -p ${REMOTE_BASE}/src"

rsync -az --delete \
  --exclude '.git' \
  --exclude 'build' \
  --exclude 'docs/assets' \
  -e "ssh ${SSH_OPTS[*]}" \
  "${ROOT_DIR}/" "${HOST}:${REMOTE_BASE}/src/"

echo "==> Building, linting, testing, and installing on ${HOST}..."
ssh "${SSH_OPTS[@]}" "$HOST" "
set -euo pipefail
export LC_ALL=C.UTF-8
export OMARCHY_PATH=/usr/share/omarchy
export XDG_RUNTIME_DIR=\"/run/user/\$(id -u)\"
export WAYLAND_DISPLAY=\"\${WAYLAND_DISPLAY:-wayland-1}\"
HIS=\$(ls -1 \"\${XDG_RUNTIME_DIR}/hypr\" 2>/dev/null | head -n1 || true)
[[ -n \$HIS ]] && export HYPRLAND_INSTANCE_SIGNATURE=\"\$HIS\"

SRC_DIR=${REMOTE_BASE}/src
BUILD_DIR=${REMOTE_BASE}/build
PLUGIN_ID=${PLUGIN_ID}

if [[ -x /usr/lib/qt6/bin/qmllint ]]; then
  echo '--- qmllint ---'
  /usr/lib/qt6/bin/qmllint --unqualified disable \"\$SRC_DIR\"/src/qml/*.qml
fi

echo '--- CMake Release build ---'
cmake -S \"\$SRC_DIR\" -B \"\$BUILD_DIR\" -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build \"\$BUILD_DIR\" -j\"\$(nproc)\"

echo '--- Offscreen ctest ---'
QT_QPA_PLATFORM=offscreen QT_FORCE_STDERR_LOGGING=1 ctest --test-dir \"\$BUILD_DIR\" --output-on-failure --no-tests=error

echo '--- Installing user-space binary, icon, launcher & skill ---'
cmake --install \"\$BUILD_DIR\" --prefix \"\$HOME/.local\" >/dev/null
\"\$HOME/.local/bin/keel\" skill install
update-desktop-database \"\$HOME/.local/share/applications\" 2>/dev/null || true

echo '--- Installing & validating Omarchy bar plugin ('\"\$PLUGIN_ID\"') ---'
PLUGIN_DIR=\"\$HOME/.config/omarchy/plugins/\$PLUGIN_ID\"
mkdir -p \"\$PLUGIN_DIR\"
cp -a \"\$SRC_DIR/plugin/.\" \"\$PLUGIN_DIR/\"
omarchy plugin validate \"\$PLUGIN_DIR\"

SHELL_JSON=\"\$HOME/.config/omarchy/shell.json\"
if [[ -f \"\$SHELL_JSON\" ]] && (( ${NO_BAR} == 0 )); then
  tmp=\"\${SHELL_JSON}.tmp.\$\$\"
  jq --arg newid \"\$PLUGIN_ID\" '
    if any(.bar.layout[]?[]?; .id == \$newid) then .
    else .bar.layout.right = ([{\"id\": \$newid, \"glyph\": \"󰘚\"}] + (.bar.layout.right // []))
    end
  ' \"\$SHELL_JSON\" > \"\$tmp\"
  chmod 600 \"\$tmp\"
  mv -f \"\$tmp\" \"\$SHELL_JSON\"
fi

omarchy-shell shell reloadPlugins >/dev/null 2>&1 || omarchy-shell shell rescanPlugins >/dev/null 2>&1 || true
\"\$HOME/.local/bin/keel\" --version
\"\$HOME/.local/bin/keel\" status
"
echo "==> Deployed cleanly to ${HOST}."
