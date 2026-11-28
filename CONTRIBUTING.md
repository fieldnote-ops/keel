# Contributing to Keel · 龙骨

Thank you for helping keep **Keel** razor-fast, truthful, and calm.

## Development Setup (Arch Linux / Omarchy 4.5)

```bash
sudo pacman -S --needed cmake ninja pkgconf qt6-base qt6-declarative qt6-svg systemd-libs jq
./bin/build
./bin/test
```

## Non-Negotiable Quality Gates

Every pull request must satisfy:

1. **Zero Background Tax**: No permanent daemon, no background `systemd` logging timer, and no `QProcess` spawning on the 1 Hz telemetry loop.
2. **All Offscreen Tests Pass (`./bin/test`)**:
   - Fast CLI unit tests (`status`, `top`, `silicon`, `reclaim`, `skill install/remove`).
   - Exact source-level bilingual parity (`src/i18n/en.json` ↔ `src/i18n/zh-CN.json`) verifying every literal `qsTr("...")` and every `%1`..`%9` placeholder matches 1:1.
   - Zero QML warnings across **three geometries**: fullscreen (`1280×820`), Hyprland 50/50 split (`700×860`), and minimum tile (`520×420`), including live language switching and X-Ray overlay toggle.
3. **Clean QML Lint & Plugin Validation**:
   ```bash
   /usr/lib/qt6/bin/qmllint --unqualified disable src/qml/*.qml
   omarchy plugin validate ./plugin
   ```
4. **Visual Verification ("The Last 2%")**:
   - Any UI change must be visually inspected on both dark (`tokyo-night`) and light (`vellum`) themes, in both `en` and `zh-CN`, at fullscreen (`1280×820`) and Hyprland split (`700×860`):
   ```bash
   omarchy agent look app --size 1280x820 --theme tokyo-night --language zh-CN -- ./build/keel
   omarchy agent look app --size 700x860  --theme vellum      --language en    -- ./build/keel
   ```
5. **Plain-Text Safety & Tabular Figures**:
   - Every QML `Label`/`Text` displaying dynamic or external system strings MUST set `textFormat: Text.PlainText`.
   - Live numeric readouts MUST enable `font.features: ({ "tnum": 1 })`.
6. **No Symlinks & No Build Artifacts in Git**: Keep the repository strictly source-only with zero symlinks (`plugin/` validation explicitly rejects symlinks).
