#!/usr/bin/env bash
# Reversible user-space uninstaller for Keel (龙骨).
set -euo pipefail

PREFIX="${HOME}/.local"
PLUGIN_ID="io.github.fieldnote-ops.keel"

while (( $# > 0 )); do
  case "$1" in
    --prefix) PREFIX="$2"; shift 2 ;;
    -h|--help)
      echo "Usage: $(basename "$0") [--prefix <dir>]"
      exit 0
      ;;
    *)
      echo "Unknown option: $1" >&2
      exit 2
      ;;
  esac
done

if command -v omarchy >/dev/null 2>&1; then
  omarchy plugin disable "$PLUGIN_ID" >/dev/null 2>&1 || true
  omarchy plugin remove "$PLUGIN_ID" --yes >/dev/null 2>&1 || true
fi

SHELL_JSON="${HOME}/.config/omarchy/shell.json"
if [[ -f "$SHELL_JSON" ]] && command -v jq >/dev/null 2>&1; then
  tmp="${SHELL_JSON}.tmp.$$"
  jq --arg id "$PLUGIN_ID" '
    .bar.layout |= with_entries(
      .value |= (if type == "array" then map(select(.id != $id)) else . end)
    ) |
    .plugins = ((.plugins // []) | map(select(.id != $id)))
  ' "$SHELL_JSON" > "$tmp"
  chmod 600 "$tmp"
  mv -f "$tmp" "$SHELL_JSON"
fi

rm -rf "${HOME}/.config/omarchy/plugins/${PLUGIN_ID}" \
       "${XDG_RUNTIME_DIR:-/tmp}/keel" \
       "${HOME}/.agents/skills/keel" \
       "${HOME}/.local/state/keel" \
       "${PREFIX}/share/keel"
rm -f "${PREFIX}/bin/keel" \
      "${PREFIX}/share/applications/keel.desktop" \
      "${PREFIX}/share/icons/hicolor/scalable/apps/keel.svg" \
      "${PREFIX}/share/licenses/keel/LICENSE"

if command -v update-desktop-database >/dev/null 2>&1; then
  update-desktop-database "${PREFIX}/share/applications" 2>/dev/null || true
fi
if command -v omarchy-shell >/dev/null 2>&1; then
  omarchy-shell shell reloadPlugins >/dev/null 2>&1 || omarchy-shell shell rescanPlugins >/dev/null 2>&1 || true
fi

echo "Keel uninstalled cleanly."
