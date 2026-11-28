# Security Policy

## Threat Model & Privilege Boundaries

**Keel** is engineered to operate with **zero root privileges by default**:

- **Unprivileged Read-Only Surface**: All six workbench views, the Omarchy bar widget (`io.github.fieldnote-ops.keel`), and every headless CLI subcommand (`status`, `who`, `top`, `silicon`, `reclaim --dry-run`) read only user-accessible `/proc`, `/sys`, `sd-journal`, `libudev`, Hyprland IPC, and read-only D-Bus properties.
- **Explicit Polkit Elevation Only**: System-wide profiling (`perf`, `bpftrace`), package cache pruning (`paccache`), journal vacuuming (`journalctl --vacuum-time=14d`), and coredump pruning (`systemd-tmpfiles --clean`) are strictly user-triggered inside the GUI workbench, show the exact shell command in plain text inside a confirmation dialog first, and invoke standard `pkexec`. The bar widget plugin **never** executes privileged operations.
- **No Secrets in Process Arguments**: Neither `keel` nor `plugin/BarWidget.qml` handles credentials or passes sensitive tokens in `argv`.
- **Anti-Footgun Guardrails**:
  - Never writes to `/proc/sys/vm/drop_caches`.
  - Never deletes active GPU/Qt shader caches (`~/.cache/mesa_shader_cache*`, `qtshadercache*`, `qmlcache`).
  - Guards `SIGTERM` and `SIGKILL` against core Wayland/session processes (`Hyprland`, `wayland-wm`, `quickshell`, `systemd`, `dbus`, `keel`, `PID <= 1`) with an explicit confirmation modal showing target name and PID.
  - Never modifies `/usr/share/omarchy` or `/usr/lib`.
- **Untrusted Input Safety**: All external strings rendered in QML (process command lines, window titles, USB descriptors, journal lines, mount paths) enforce `textFormat: Text.PlainText` to prevent rich-text/HTML injection.

## Reporting a Vulnerability

Please report security issues privately via GitHub Security Advisories on `https://github.com/fieldnote-ops/keel/security/advisories/new` or by email to `lchysh@foxmail.com`. Include reproduction steps and `keel --version` output.
