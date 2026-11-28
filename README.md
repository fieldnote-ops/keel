<div align="center">
  <img src="share/keel.svg" width="76" height="76" alt="Keel emblem" />
  <h1>Keel · 龙骨</h1>
  <p><strong>Zero-daemon C++20/Qt6 Linux diagnostics workbench for Omarchy 4.5 — PSI pressure stalls, interactive flame-graph profiler (<code>perf</code> / <code>eBPF</code>), port &amp; cgroup tracer, USB4/NVMe link audit, Btrfs-safe reclaim &amp; millisecond JSON CLI for AI agents.</strong></p>
  <p>
    <a href="https://github.com/fieldnote-ops/keel/actions/workflows/ci.yml"><img src="https://github.com/fieldnote-ops/keel/actions/workflows/ci.yml/badge.svg" alt="CI" /></a>
    <a href="https://github.com/fieldnote-ops/keel/releases/latest"><img src="https://img.shields.io/github/v/release/fieldnote-ops/keel?color=9ece6a" alt="Latest Release" /></a>
    <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="MIT License" /></a>
    <img src="https://img.shields.io/badge/C%2B%2B20-Qt6%20Quick-7aa2f7.svg" alt="C++20 Qt6 Quick" />
    <img src="https://img.shields.io/badge/When%20Closed-0%20MB%20%C2%B7%200%20Daemon-9ece6a.svg" alt="0 MB When Closed" />
    <img src="https://img.shields.io/badge/Omarchy-4.5%20Quattro-bb9af7.svg" alt="Omarchy 4.5" />
  </p>
  <p><strong>English</strong> · <a href="README.zh-CN.md">简体中文</a> · <a href="#installation">2-Line Arch Install</a> · <a href="https://github.com/fieldnote-ops/keel-bar">Omarchy Bar Plugin</a></p>
</div>

---

<p align="center">
  <img src="docs/assets/hero-en.png" alt="Keel 1 · Pulse (PSI Stalls & 22-Thread Compute Field) and 3 · Trace (Zero-Root Flame Graph & perf/eBPF Profiler)" width="100%" />
</p>

<p align="center">
  <img src="docs/assets/silicon-light-split.png" alt="Keel 4A · Core Silicon — Battery Wear, Power Profiles, Dual NVMe PCIe Link Audit, GPU RC6 & Fans" width="49%" />
  <img src="docs/assets/atlas-en-light-split.png" alt="Keel 6 · Atlas — Live-Wired Linux Kernel Contract Fieldbook & Reproducible CLI" width="49%" />
</p>

## Why Keel (Instead of Six Separate Polling Bar Widgets)?

Most Linux desktop monitors either keep background daemons spinning while you are not looking, force you to stack half a dozen Quickshell polling widgets (one for CPU/RAM, one for ports, one for coredumps, one for disk space, one for drives), or offer placebo "RAM cleaners" that wipe your VFS page cache.

**Keel collapses six deep kernel & hardware diagnostics workflows into one 432 KB native C++20/Qt6 package + one quiet Omarchy bar glyph ([`fieldnote-ops/keel-bar`](https://github.com/fieldnote-ops/keel-bar)), governed by five non-negotiable constraints:**

1. **Zero Background Tax** — **`0 MB` RSS and `0.00%` CPU** when closed. No resident daemon, no background polling service, no unbounded log growth.
2. **Capabilities Beyond Pure QML Scripts** — Native Linux **PSI** (`/proc/pressure/*`) stall diagnostics, zero-root + Polkit **`perf`/`bpftrace` interactive flame graphs**, **USB4 480 Mbps & NVMe PCIe link-downgrade auditing**, zero-polling **`AF_NETLINK` udev hotplug flight recorder**, and **Btrfs CoW-aware, shader-cache-safe storage reclamation**.
3. **Persistent-FD, Zero-Fork Telemetry** — Active 1 Hz telemetry reads kernel interfaces via persistent file descriptors (`pread`, `0 fork/s`, ~`32–38 MiB` USS), automatically suspends to **`0 Hz`** when unfocused, and reports its own live CPU/USS/pread cost in the footer.
4. **GUI + Millisecond Agent CLI Isomorphism** — Every workflow pairs a keyboard-first Qt6 Quick workbench with a pure-C++ pre-GUI CLI (`keel status --json`, `keel who :5432 --json`, `keel top`, `keel silicon`, `keel reclaim --dry-run`) that bypasses Wayland/Qt startup and ships an AI coding agent skill via `keel skill install`.
5. **Hyprland Tiling, Theme & Live Learning Native** — Live-tracks Omarchy's active dark/light `colors.toml`, corner radius, and font scale across fullscreen (`1280×820`), 50/50 split (`700×860`), quarter-tile (`700×450`), and compact panes (`520×420`), with instant 0 ms bilingual `English` / `中文` switching and contextual **X-Ray (`I`) & Atlas (`6`)** kernel references.

---

## Six Orthogonal Workspaces

| Key | Workspace | Capabilities |
| :-: | :--- | :--- |
| **`1`** | **Pulse** (`脉象`) | Exception-first posture (`NOMINAL` / `WATCH` / `ACTION`) with thermal hysteresis, per-thread P / E / LP-E oscilloscope signal field, Linux PSI (`cpu`, `memory`, `io`), 5-layer memory anatomy (`Anon`, `Zswap`, `Slab`, `PageCache`, `Swap`), storage/network/thermals, and clickable Top Active Coalitions. |
| **`2`** | **Entities** (`寻踪`) | Synchronized **Apps & Coalitions** (`cgroup v2` + Hyprland windows + PSS), **Processes**, and **Systemd Services** (`user` + `system` + live `sd-journal` tail). Reverse-locate `:port`, `/mount`, PID, or pick the active Hyprland window; `SIGSTOP` freeze/resume; guarded `SIGTERM`/`SIGKILL` with core session protection. |
| **`3`** | **Trace** (`剖析`) | Instant zero-privilege kernel wait-channel/cgroup flame graph with double-click zoom & breadcrumb trail, on-demand Polkit `perf` On-CPU & `bpftrace` Off-CPU captures, top leaf cross-highlighting, wakeup leaders, suspend-drift-aware boot waterfall, and `coredumpctl` crash forensics. |
| **`4`** | **Silicon & Bus** (`硬体与外设`) | **`4A` Core Silicon**: battery chemical wear/cycles & live D-Bus/EPP power profile switcher, dual NVMe PCIe link-degradation audit, GPU DRM/RC6/VA-API scanout, multi-zone thermals & fans.<br>**`4B` Peripherals & Hotplug**: 8-family governance (USB4/USB 480 Mbps cable downgrade detector, external SSD safe unmount + power-off, touchpad/audio/Wi-Fi/Bluetooth one-click Omarchy reset, IPU6 V4L2 camera deduplicator & privacy consumer check, FIDO2/serial ACL audit) + zero-polling `AF_NETLINK` **Hotplug Flight Recorder**. |
| **`5`** | **Reclaim** (`清源`) | Btrfs CoW snapshot awareness, 3-tier evidence-graded storage reclamation (`SAFE` / `REBUILD` / `AUDIT`) with confirmation modal & exact CLI preview, strict Mesa/Qt shader-cache protection (never runs `drop_caches`), dormant `target/`/`build/` finder, async background deletion, and clickable **Disk Lens** directory treemap. |
| **`6`** | **Atlas** (`格物`) + **`I` X-Ray** | Six live-wired Linux & Omarchy fieldbook chapters and a global contextual X-Ray drawer (`Live Machine Reading` × `Kernel Contract & Cost` × `Equivalent CLI` × `Operational Thresholds`). |

<details>
<summary><strong>More Screenshots (Dark Tokyo Night + Bilingual X-Ray · Entities · Peripherals · Reclaim · 520×420 Compact)</strong></summary>
<br/>
<p align="center">
  <img src="docs/assets/pulse-dark-full.png" alt="1 · Pulse + X-Ray Drawer in Tokyo Night Dark (Bilingual zh-CN)" width="100%" />
</p>
<p align="center">
  <img src="docs/assets/entities-dark-split.png" alt="2 · Entities in 700x860 split" width="49%" />
  <img src="docs/assets/peripherals-dark-split.png" alt="4B · Peripherals & udev Hotplug in 700x860 split" width="49%" />
</p>
<p align="center">
  <img src="docs/assets/reclaim-dark-full.png" alt="5 · Reclaim & Disk Lens (1280x820)" width="100%" />
</p>
<p align="center">
  <img src="docs/assets/compact-520-light.png" alt="Compact 520x420 ultra-narrow pane" width="56%" />
</p>
</details>

---

## Installation

### Option 1: Prebuilt Arch Linux `x86_64` Package (Fastest — No Compilation)

Install the prebuilt native workbench + headless CLI directly from [GitHub Releases](https://github.com/fieldnote-ops/keel/releases/latest) (built and `ctest`-verified in Arch Linux CI, with `SHA256SUMS`), then optionally enable the Omarchy 4.5 bar plugin:

```bash
sudo pacman -U https://github.com/fieldnote-ops/keel/releases/latest/download/keel-x86_64.pkg.tar.zst
# Optional — install & enable the Omarchy 4.5 bar widget plugin:
omarchy plugin add https://github.com/fieldnote-ops/keel-bar.git --enable
```

*(Optional runtime tools for on-demand profiling, package cache pruning, and safe external drive eject: `sudo pacman -S --needed perf bpftrace pacman-contrib udisks2`.)*

### Option 2: Build & Install in User-Space from Source

Never touches `/usr/share/omarchy` or system directories; installs `~/.local/bin/keel`, desktop launcher, icon, bundled AI agent skill, and the optional Omarchy bar widget (`io.github.fieldnote-ops.keel`):

```bash
sudo pacman -S --needed cmake ninja pkgconf qt6-base qt6-declarative qt6-svg systemd-libs
git clone https://github.com/fieldnote-ops/keel.git
cd keel
./scripts/install.sh
```

To uninstall completely and revert `shell.json`:

```bash
./scripts/uninstall.sh
```

### Option 3: Build Arch Package Locally (`makepkg`)

```bash
cd packaging
makepkg -si
```

After package installation, optionally install and enable the companion Omarchy bar widget ([`fieldnote-ops/keel-bar`](https://github.com/fieldnote-ops/keel-bar)) in user-space:

```bash
omarchy plugin add https://github.com/fieldnote-ops/keel-bar.git --enable
```

---

## Headless CLI & AI Agent Integration

All CLI subcommands execute in pure C++ before initializing QtGui/Wayland, emit ANSI formatting on TTY (respecting `NO_COLOR`), and support `--json` for scripts and coding agents:

```bash
keel status [--json | --bar-json]       # Overall Nominal/Watch/Action, load, PSI, RAM/cache, root space, power/temp
keel who :5432 [--json]                 # Locate PID, cgroup/systemd unit, and cmdline owning a TCP/UDP port
keel who /mnt/external [--json]         # Locate open FDs or working directories blocking unmount
keel top --limit 15 [--json]            # Top processes ranked by exclusive USS memory + CPU time with systemd units
keel silicon [--json]                   # Live power profile, battery wear, NVMe PCIe link width, USB 480Mbps warnings
keel reclaim --dry-run [--json]         # Non-destructive Btrfs-aware cache audit (protects Mesa/Qt shader caches)
keel skill install                      # Install ~/.agents/skills/keel/SKILL.md for AI coding agents
keel --page 3                           # Jump directly into workspace 1..6 (or --find :5432)
```

---

## Keyboard Shortcuts

| Key | Action |
| :--- | :--- |
| `1` .. `6` | Switch workspace (`Pulse` / `Entities` / `Trace` / `Silicon & Bus` / `Reclaim` / `Atlas`) |
| `/` or `Ctrl+K` / `Ctrl+F` | Focus reverse locator (`:port`, `/mount`, PID, app, or systemd unit) |
| `J` / `K` or `↓` / `↑` | Step through coalitions, processes, or services in `[2] Entities` |
| `B` | Toggle Core Silicon (`4A`) ↔ Peripherals & Hotplug (`4B`) |
| `Backspace` | Ascend one directory level in `[5] Reclaim` Disk Lens |
| `I` | Toggle contextual Kernel & CLI X-Ray Drawer |
| `Y` | Copy active X-Ray / Atlas CLI one-liner |
| `Ctrl+L` | Instant live switch between `English` and `中文` |
| `Space` | Pause / resume live telemetry sampling |
| `R` | Force immediate refresh of active workspace |
| `?` or `F1` | Toggle keyboard shortcut reference |
| `Q` or `Ctrl+Q` | Quit (`0 MB` background footprint) |

---

## Security & Privilege Boundaries

See [SECURITY.md](SECURITY.md) for the full threat model. In short:
- **Zero root by default**: all 6 workspaces, the bar widget, and every CLI subcommand work unprivileged.
- **Explicit Polkit transparency**: privileged actions (system-wide `perf`/`bpftrace`, `paccache`, `journalctl --vacuum`) are strictly user-initiated, preview the exact command in plain text before execution, and never run from the bar plugin.
- **Safe by construction**: Keel never runs `drop_caches`, never wipes active GPU/Qt shader caches (`mesa_shader_cache*`, `qtshadercache*`), and guards `SIGTERM`/`SIGKILL` against core Wayland/session processes.

---

## Development & Documentation

- [docs/architecture.md](docs/architecture.md) — Architecture, zero-fork FD telemetry design, and Omarchy 4.5 contracts
- [CONTRIBUTING.md](CONTRIBUTING.md) — Local build (`./bin/build`), offscreen test suite (`./bin/test`), i18n parity gate, and visual verification rules
- [CHANGELOG.md](CHANGELOG.md) — Release history

## License & Acknowledgments

MIT License — see [LICENSE](LICENSE).
Theme watching and live translation architecture follow [Omacut / Omarchy App Templates](https://omarchy.org) (MIT, David Heinemeier Hansson).
