# Changelog

All notable changes to **Keel (龙骨)** are documented in this file.
Format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and [Semantic Versioning](https://semver.org/).

## [0.1.1] - 2026-11-28

### Added
- **Automated Prebuilt Arch Linux (`x86_64`) Releases**: GitHub Actions release workflow builds, `ctest`-verifies, `pacman -U`-tests, and publishes `keel-x86_64.pkg.tar.zst` + `SHA256SUMS` for instant one-line installation without local compilation.

### Security & Hardening
- Hardened the Omarchy bar widget (`BarWidget.qml`) to match the Omarchy Plugin Marketplace security baseline: removed `/tmp` fallback when `XDG_RUNTIME_DIR` is unset, replaced dynamic command string concatenation in `launchKeel()` with a static allowlist, and added `Process` exec-failure guarding for missing binaries.
- Added `options=('!debug')` to `packaging/PKGBUILD` for lean Arch binary packages and linked the standalone companion plugin repo (`fieldnote-ops/keel-bar`).

## [0.1.0] - 2026-11-28

### Added
- **Native C++20 + Qt6 Quick Workbench (`keel`)** with six keyboard-first workspaces (`1 · Pulse`, `2 · Entities`, `3 · Trace`, `4 · Silicon & Bus`, `5 · Reclaim`, `6 · Atlas`) and global contextual X-Ray drawer (`I`).
- **Zero-Tax Telemetry Engine**: persistent-FD `pread` sampling (`0 fork/s`), focus-gated `0 Hz` idle suspension, thermal hysteresis filtering, honest self-footprint status rail, and plain-text geometry state (`~/.local/state/keel/ui.ini`).
- **Fast Headless CLI & Agent Skill**: pure-C++ pre-GUI subcommands (`status`, `who`, `top`, `silicon`, `reclaim --dry-run`, `skill install`) with TTY ANSI formatting (`NO_COLOR`-safe) and structured `--json` output.
- **8-Family Peripheral Governance & udev Hotplug Flight Recorder**: USB4/USB 480 Mbps cable downgrade detection, external NVMe/USB safe unmount + power-off, Omarchy one-click subsystem recovery (`trackpad`, `audio`, `wifi`, `bluetooth`), IPU6 V4L2 camera deduplication & privacy check, and zero-polling `AF_NETLINK` event stream.
- **Btrfs-Aware Storage Curator & Disk Lens**: 3-tier reclamation with confirmation modal, exact CLI preview, strict Mesa/Qt shader-cache lock, async background removal, and clickable path breadcrumbs.
- **Full Hyprland Tiling & Theme Fidelity**: responsive reflow across fullscreen (`1280×820`), 50/50 vertical split (`700×860`), quarter-screen (`700×450`), and compact panes (`520×420`), live Omarchy dark/light theme sync, and instant 0 ms bilingual `English` / `中文` switching (`168` verified QML catalog keys).
- **Omarchy 4.5 Bar Widget Plugin (`io.github.fieldnote-ops.keel`)**: quiet posture indicator with headroom micro-bars, 3-up workspace jump actions, and honest missing-binary degradation.
- **Packaging & CI**: Arch Linux `packaging/PKGBUILD`, user-space `scripts/install.sh` / `uninstall.sh`, and Arch Linux container GitHub Actions CI.
