# Keel (`keel` / `io.github.fieldnote-ops.keel`) — Engineering & Agent Invariants

Follow these domain-specific engineering rules whenever editing this repository:

## 1. Zero-Tax Resource Discipline (Non-Negotiable)
- **No permanent daemon**: `keel` runs zero background processes when closed. Never add always-on `systemd` logging timers that append unbounded `.jsonl` files.
- **Fast headless CLI path (`< 5 ms`)**: Subcommands (`status`, `who`, `top`, `silicon`, `reclaim`, `skill`, `--help`, `--version`) MUST execute in pure C++ BEFORE constructing `QGuiApplication`, avoiding Qt Quick/Wayland/RHI startup overhead.
- **Zero-fork live telemetry**: Inside the GUI workbench, never spawn `QProcess` on a periodic 1 Hz timer. Read `/proc/*` and `/sys/*` via persistent file descriptors (`pread`) or native sockets/D-Bus (`QLocalSocket` to Hyprland, `QDBusConnection` to `systemd` / `UPower.PowerProfiles`, `libudev` `QSocketNotifier`, `libsystemd` `sd_journal`). Offload heavy directory/process scans to `QtConcurrent::run`.
- **Focus & visibility gating**: Pause periodic sampling (`0 Hz`) whenever the application window is inactive, hidden, or minimized; resume seamlessly via monotonic kernel counters on focus.
- **Honest self-accounting**: Always expose `keel`'s own live CPU %, USS MiB, and `pread`/s in the status footer.

## 2. Host Independence & Safety Boundaries
- Never hardcode personal hostnames, home paths, single-laptop PCI addresses, specific UUIDs, or fixed core counts. Discover CPU hybrid tiers (`P`/`E`/`LP-E`), NVMe controllers, thermal zones, batteries, mounts, power profiles, and peripherals dynamically.
- User-space scripts (`scripts/install.sh`, `scripts/uninstall.sh`) ONLY touch `~/.local/` and `~/.config/omarchy/plugins/io.github.fieldnote-ops.keel/`. Never modify `/usr/share/omarchy` or `/usr/lib`.
- Never execute `drop_caches` or wipe active GPU/Qt shader caches (`mesa_shader_cache*`, `qtshadercache*`, `qmlcache`).
- Privileged actions (system-wide `perf`/`bpftrace`, `paccache`, `journalctl --vacuum`) are strictly manual, preview the exact command in plain text inside a confirmation dialog first, and never run from `plugin/BarWidget.qml`.

## 3. UI Craft, Theme Fidelity & Bilingual Quality (`en` + `zh-CN`)
- Every QML `Text`/`Label` displaying external or dynamic data (`cmdline`, window titles, unit names, paths, USB strings, journal lines) MUST set `textFormat: Text.PlainText`.
- Use tabular figures (`font.features: ({ "tnum": 1 })`) on all live numeric readouts to prevent horizontal jitter.
- Every user-facing string in QML (`qsTr(...)`) MUST exist in both `src/i18n/en.json` and `src/i18n/zh-CN.json` (and `plugin/i18n/{en,zh-CN}.json`), verified automatically by `./bin/test`.
- Copywriting must remain empirical, calm, and actionable — zero "health score", "one-click boost", or alarmist bloatware phrasing.
- **Hyprland Tiling First**: Every workspace MUST reflow cleanly across fullscreen (`1280×820`), 50/50 vertical split (`700×860`), quarter-screen (`700×450`), and minimum size (`520×420`) with zero clipped controls, zero overlapping text, floating overlay X-Ray drawer below `1040px`, and dedicated scrollbar gutters.
- **Obsess over the last 2%**: Inspect rendered screenshots across dark (`tokyo-night`) and light (`vellum`) themes and both locales before shipping UI changes.
