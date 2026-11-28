# Keel Architecture

Keel is structured as a single native **C++20 + Qt6 Quick** executable (`keel`) paired with an optional zero-daemon **Omarchy 4.5 Quickshell bar widget** (`plugin/`, ID `io.github.fieldnote-ops.keel`).

```mermaid
flowchart TB
    CLI["Pure-C++ Fast CLI (src/fast_cli.cpp)\nstatus · who · top · silicon · reclaim · skill\n< 5 ms · zero QtGui/Wayland init"]
    GUI["Qt6 Quick Workbench (src/qml/*.qml)\n6 Workspaces + Contextual X-Ray Drawer"]
    BAR["Omarchy Bar Widget (plugin/BarWidget.qml)\nWatchedFile bar.json + 30s fallback CLI"]

    subgraph CORE["Native C++20 Probes & Engines (keel_core)"]
        SYS["SysProbe\n22 persistent FDs · pread 0 fork/s\nPSI · CPU tiers · Mem · Disk · Net · Thermal"]
        ENT["EntityProbe\nQtConcurrent /proc + smaps_rollup + Hyprland IPC\nsystemd D-Bus + libsystemd sd-journal"]
        TRC["TraceEngine + FlameGraphItem\nZero-root wchan census · Polkit perf/bpftrace\nBoot waterfall · coredumpctl"]
        HW["HardwareProbe\nUPower D-Bus / EPP · NVMe PCIe · DRM\n8-family peripherals + AF_NETLINK libudev"]
        REC["ReclaimEngine\nBtrfs CoW awareness · 3-tier curator\nAsync QtConcurrent clean · statx Disk Lens"]
        ATL["AtlasKnowledge\nLive-bound 3-Axis bilingual OS fieldbook"]
    end

    CLI -.->|"keel status --bar-json"| BAR
    SYS -->|"atomic QSaveFile bar.json"| BAR
    GUI --> CORE
```

## Key Design Decisions

### 1. Pre-GUI Pure-C++ Fast Path (`src/fast_cli.cpp`)
`main()` invokes `tryRunFastCli()` **before** constructing `QGuiApplication`. Headless subcommands (`status`, `who`, `top`, `silicon`, `reclaim`, `skill`, `--version`, `--help`) never touch Wayland, OpenGL/RHI, or QML, making them safe for high-frequency scripts, AI coding agents, and the Quickshell bar plugin fallback.

### 2. Persistent-FD Telemetry & Focus Gating (`src/probes/sys_probe.cpp`)
- Opens long-lived `O_RDONLY | O_CLOEXEC` descriptors for `/proc/stat`, `/proc/loadavg`, `/proc/meminfo`, `/proc/pressure/{cpu,memory,io}`, `/proc/diskstats`, `/proc/net/dev`, `/proc/self/{stat,statm}`, `hwmon` temperature/fan nodes, and `power_supply` status/capacity/power nodes.
- Samples via `pread(..., 0)` once per second when focused (`0 fork/s`), pausing the timer completely (`0 Hz`) whenever `ApplicationWindow.active` becomes `false`.
- Applies multi-tick thermal hysteresis (`m_hotWatchStreak`, `m_hotActionStreak`, EMA) so 1–2 second Turbo Boost spikes never trigger false alarms.
- Atomically writes `$XDG_RUNTIME_DIR/keel/bar.json` via `QSaveFile` so the bar widget stays live-synced with zero extra forks while the workbench is open.

### 3. Event-Driven Hardware & Non-Blocking Heavy Scans
- **Hotplug Flight Recorder**: `HardwareProbe` binds directly to `libudev` `AF_NETLINK` (`KOBJECT_UEVENT`) via `QSocketNotifier` — `0.00%` CPU when idle, instant live refresh on plug/unplug, with battery tick noise filtered out.
- **Power Profile Detection**: Queries `org.freedesktop.UPower.PowerProfiles` (`ActiveProfile`) over system D-Bus first, falling back to `/sys/firmware/acpi/platform_profile` and `/sys/devices/system/cpu/cpu0/cpufreq/energy_performance_preference`.
- **Async Concurrency**: `EntityProbe` process/cgroup/port aggregation and `ReclaimEngine` filesystem scans & directory deletions run off the UI thread via `QtConcurrent::run` with atomic shutdown guards (`m_shuttingDown` + `waitForFinished()` in destructors).

### 4. Omarchy Theme, i18n & Responsive Tiling
- **Theme (`src/theme.cpp`)**: Watches `~/.local/state/omarchy/current/theme/colors.toml` and `shell.toml` via `QFileSystemWatcher` and listens to Hyprland `.socket2.sock` `configreloaded>>` events for live corner rounding sync.
- **Live Bilingual Translation (`src/translator.cpp`)**: Installs a custom `QTranslator` backed by embedded `src/i18n/{en,zh-CN}.json` and triggers `QQmlEngine::retranslate()` on `Ctrl+L` with zero restart.
- **Responsive Breakpoints**:
  - `< 1040px`: X-Ray Drawer switches from side-by-side column to floating right-edge overlay with click-to-dismiss scrim.
  - `< 980px`: Top instrument rail and bottom status footer switch to compact mode.
  - `< 880–920px`: Multi-column workspace grids collapse cleanly to full-width vertical stacks with `KeelScrollBar` gutters.
  - `< 600px`: Top nav switches to ultra-compact `1..6` + `I` rail for `520×420` minimum tiles.
