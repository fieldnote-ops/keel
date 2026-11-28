<div align="center">
  <img src="share/keel.svg" width="76" height="76" alt="Keel 龙骨徽标" />
  <h1>Keel · 龙骨</h1>
  <p><strong>面向 Omarchy 4.5 的零常驻 C++20/Qt6 原生 Linux 深度诊断工作台 — 集 PSI 压力停顿、交互式内核火焰图剖析（<code>perf</code> / <code>eBPF</code>）、端口与 Cgroup 寻踪、USB4/NVMe 链路排雷、Btrfs 安全清源与毫秒级 AI Agent JSON CLI 于一体。</strong></p>
  <p>
    <a href="https://github.com/fieldnote-ops/keel/actions/workflows/ci.yml"><img src="https://github.com/fieldnote-ops/keel/actions/workflows/ci.yml/badge.svg" alt="CI" /></a>
    <a href="https://github.com/fieldnote-ops/keel/releases/latest"><img src="https://img.shields.io/github/v/release/fieldnote-ops/keel?color=9ece6a" alt="最新版本" /></a>
    <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="MIT License" /></a>
    <img src="https://img.shields.io/badge/C%2B%2B20-Qt6%20Quick-7aa2f7.svg" alt="C++20 Qt6 Quick" />
    <img src="https://img.shields.io/badge/%E5%85%B3%E7%AA%97%E5%90%8E%E5%8F%B0-0%20MB%20%C2%B7%200%20%E5%AE%88%E6%8A%A4%E8%BF%9B%E7%A8%8B-9ece6a.svg" alt="关窗 0 MB" />
    <img src="https://img.shields.io/badge/Omarchy-4.5%20Quattro-bb9af7.svg" alt="Omarchy 4.5" />
  </p>
  <p><a href="README.md">English</a> · <strong>简体中文</strong> · <a href="#快速安装">两行命令安装</a> · <a href="https://github.com/fieldnote-ops/keel-bar">Omarchy 顶栏插件</a></p>
</div>

---

<p align="center">
  <img src="docs/assets/pulse-dark-full.png" alt="Keel 1 · 脉象与格物透视抽屉（Tokyo Night 深色）" width="100%" />
</p>

<p align="center">
  <img src="docs/assets/trace-dark-split.png" alt="Keel 3 · 剖析 — 零权限内核等待通道火焰图与 perf/eBPF 采样（700x860 分屏）" width="49%" />
  <img src="docs/assets/peripherals-dark-split.png" alt="Keel 4B · 外设拓扑、USB4 链路排雷与 AF_NETLINK 热插拔黑匣子（700x860 分屏）" width="49%" />
</p>

<details>
<summary><strong>更多实机截图（Vellum 浅色英文双栏 · 寻踪 · 核心硅片 · 清源透视镜 · 520×420 极窄窗）</strong></summary>
<br/>
<p align="center">
  <img src="docs/assets/hero-en.png" alt="Keel 英文双栏展示（1 · Pulse PSI + 3 · Trace Flame Graph）" width="100%" />
</p>
<p align="center">
  <img src="docs/assets/entities-dark-split.png" alt="2 · 寻踪 Entities（700x860 分屏）" width="49%" />
  <img src="docs/assets/silicon-light-split.png" alt="4A · 核心硅片（Vellum 浅色 700x860）" width="49%" />
</p>
<p align="center">
  <img src="docs/assets/reclaim-dark-full.png" alt="5 · 清源与目录透视镜（1280x820）" width="100%" />
</p>
<p align="center">
  <img src="docs/assets/compact-520-light.png" alt="520x420 极窄平铺窗自适应" width="56%" />
</p>
</details>

## 为什么造「龙骨」（而不是在顶栏叠 6 个轮询插件）？

传统桌面「系统管家」常常在后台养着耗电守护进程，或者逼用户在顶栏同时装 6 个彼此轮询的 Quickshell 小插件（监控、端口、崩溃、磁盘、外设各自起定时器），甚至提供毁掉 Linux 页缓存的伪「一键加速」。

**Keel 将六大深度诊断工作流收口进单个 432 KB 的原生 C++20/Qt6 安装包 + 1 个安静顶栏图标（[`fieldnote-ops/keel-bar`](https://github.com/fieldnote-ops/keel-bar)），坚守五条工程铁律：**

1. **关闭即零耗（Zero Background Tax）** — 关闭窗口后后台 **`0 MB` RSS / `0.00%` CPU**，无常驻守护进程，不写无限膨胀的后台日志。
2. **突破纯 QML 插件的能力天花板** — 原生实现 Linux **PSI 压力停顿**诊断、零权限 + Polkit **`perf`/`bpftrace` 交互式火焰图**、**USB4 480Mbps 与 NVMe PCIe 链路降级审计**、零轮询 **`AF_NETLINK` 热插拔黑匣子**，以及 **Btrfs CoW 感知且锁定保护 Mesa/Qt 着色器缓存** 的安全清源。
3. **持久文件句柄、零派生采样** — 前台 `1 Hz` 采样通过持久 FD `pread` 直读内核（`0 fork/s`，独占内存约 `32–38 MiB` USS），窗口失焦自动挂起至 **`0 Hz`**，并在底栏实时坦诚公示自身开销。
4. **GUI 与毫秒级 Agent CLI 同构** — 所有诊断能力均内置纯 C++ 毫秒级无头命令行（`keel status --json`、`keel who :5432 --json`、`keel top`、`keel silicon`、`keel reclaim --dry-run`），绕过 GUI/Wayland 初始化即可服务人类终端与 AI Agent，支持 `keel skill install`。
5. **原生 Hyprland 平铺、主题联动与活体格物** — 实时跟随 Omarchy 深/浅 `colors.toml` 主题、圆角与字号，适配 `1280×820` 满屏至 `520×420` 极窄窗；`Ctrl+L` 0ms 中英热切，随时按 `I` 唤出上下文内核契约与等效终端命令。

---

## 六大工作区一览

| 快捷键 | 工作区 | 核心能力 |
| :-: | :--- | :--- |
| **`1`** | **脉象（Pulse）** | 异常优先总判定（`稳态` / `关注` / `处置`，带热滞回防睿频瞬冲误报）、P / E / LP-E 异构线程示波场、Linux PSI（CPU / 内存 / IO）、五层物理内存解剖、存储/网络/温控与可点击跳转的高占应用聚簇。 |
| **`2`** | **寻踪（Entities）** | 联动 **应用聚簇（Cgroup v2 + Hyprland 窗口 + PSS）**、**进程与线程**、**系统与用户服务（含 `sd-journal` 实时日志流）**；按 `/` 反查 `:端口`、`/挂载路径`、PID 或拾取活跃窗口；支持 `SIGSTOP` 冰冻暂停，并对核心桌面会话组件的停止/强杀提供二次警示防护。 |
| **`3`** | **剖析（Trace）** | 零特权实时内核等待通道/Cgroup 火焰图（支持双击下钻、面包屑回溯与热点联动高亮）、按需 Polkit 授权 `perf` On-CPU 与 `bpftrace` Off-CPU 采样、唤醒排行、自动剔除休眠偏移的启动瀑布条与 `coredumpctl` 崩溃取证。 |
| **`4`** | **硬体与外设（Silicon & Bus）** | **`4A` 核心硅片**：电池化学损耗/循环与实时 D-Bus/EPP 电源档位切换、双 NVMe PCIe 链路降级审计、核显 DRM/RC6/VA-API 管线、多温区探头与双风扇。<br>**`4B` 外设拓扑与热插拔**：八大外设排雷（USB4/Type-C 480Mbps 线材降速告警、外置固态安全卸载断电、触控板/声学栈/Wi-Fi/蓝牙一键 Omarchy 自愈、IPU6 相机子节点去重与隐私占用追踪、FIDO2/串口权限校验）+ 静默 `0.00% CPU` 的 `AF_NETLINK` 热插拔事件黑匣子。 |
| **`5`** | **清源（Reclaim）** | Btrfs 快照空间感知、三级风险分级清理（`零风险` / `可重建` / `审阅`）、执行前明文命令确认弹窗、严格锁定保护 Mesa/Qt 热着色器缓存（绝不执行 `drop_caches`）、休眠 `target/`/`build/` 探测、异步后台删除与可点击下钻的**目录透视镜**。 |
| **`6`** | **格物（Atlas）** + **`I` 透视** | 六大深度活体内核与 Omarchy 机制手记 + 全局上下文透视抽屉（本机实测读数 × 内核契约代价 × 等效终端命令 × 工程实战阈值），`Ctrl+L` 0ms 中英热切。 |

---

## 快速安装

### 方式一：预编译 Arch Linux `x86_64` 包（最快，免编译）

直接安装 GitHub Actions 官方 Arch 容器编译并经过 `ctest` 与 `pacman -U` 验证的二进制包（附带 `SHA256SUMS`）：

```bash
sudo pacman -U https://github.com/fieldnote-ops/keel/releases/latest/download/keel-x86_64.pkg.tar.zst
# 可选 — 安装并启用 Omarchy 4.5 顶栏插件：
omarchy plugin add https://github.com/fieldnote-ops/keel-bar.git --enable
```

*(可选运行时工具，用于解锁按需火焰图采样、包缓存修剪与外置盘安全断电：`sudo pacman -S --needed perf bpftrace pacman-contrib udisks2`。)*

### 方式二：用户态源码一键编译安装（零系统目录侵入）

仅安装至 `~/.local/` 与 `~/.config/omarchy/plugins/io.github.fieldnote-ops.keel/`，绝不修改 `/usr/share/omarchy`：

```bash
sudo pacman -S --needed cmake ninja pkgconf qt6-base qt6-declarative qt6-svg systemd-libs
git clone https://github.com/fieldnote-ops/keel.git
cd keel
./scripts/install.sh
```

完整无损卸载：

```bash
./scripts/uninstall.sh
```

### 方式三：本地 Arch 打包安装（`makepkg`）

```bash
cd packaging
makepkg -si
```

安装完 `keel` 主程序后，可直接通过 Omarchy 官方插件命令安装独立的顶栏插件仓（[`fieldnote-ops/keel-bar`](https://github.com/fieldnote-ops/keel-bar)）：

```bash
omarchy plugin add https://github.com/fieldnote-ops/keel-bar.git --enable
```

---

## 无头 CLI 与 AI Agent 技能

所有子命令均在进入 Qt/Wayland 前以纯 C++ 极速完成，支持终端自动着色（遵守 `NO_COLOR`）与结构化 `--json`：

```bash
keel status [--json | --bar-json]       # 系统总态、负载、PSI、内存/页缓存、根分区余量、供电与核心温度
keel who :5432 [--json]                 # 秒查占用某 TCP/UDP 端口的 PID、systemd 单元与完整命令行
keel who /mnt/external [--json]         # 秒查阻碍外置盘卸载的文件句柄或工作目录进程
keel top --limit 15 [--json]            # 按独占物理内存 (USS) + 累计 CPU 排序并归属 systemd 单元
keel silicon [--json]                   # 实时电源档位、电池损耗、NVMe PCIe 链路宽度、USB 降速排雷
keel reclaim --dry-run [--json]         # 只读 Btrfs 感知空间审计（自动保护 GPU/Qt 着色器缓存）
keel skill install                      # 安装 ~/.agents/skills/keel/SKILL.md 供 AI Agent 调用
```

---

## 常用快捷键

| 键位 | 功能 |
| :--- | :--- |
| `1` .. `6` | 切换六大工作区（脉象 / 寻踪 / 剖析 / 硬体与外设 / 清源 / 格物） |
| `/`、`Ctrl+K`、`Ctrl+F` | 聚焦反向寻踪框（支持 `:端口`、`/路径`、PID、应用名、服务名） |
| `J` / `K` 或 `↓` / `↑` | 在 `[2] 寻踪` 列表中上下步进并实时切换日志流 |
| `B` | 在 `4A 核心硅片` 与 `4B 外设热插拔` 之间切换 |
| `Backspace` | 在 `[5] 清源` 目录透视镜返回上一级 |
| `I` | 展开 / 收起上下文内核原理与 CLI 透视抽屉 |
| `Y` | 复制当前透视卡或格物章节的终端命令 |
| `Ctrl+L` | 0ms 无重启切换中文 / English |
| `Space` / `R` | 暂停恢复采样 / 立即刷新当前工作区 |
| `?` / `Q` | 打开键位速查面板 / 退出（后台零占用） |

---

## 安全边界、架构与开源协议

- 安全与特权边界声明：[SECURITY.md](SECURITY.md)
- 工程架构文档：[docs/architecture.md](docs/architecture.md)
- 参与贡献指南：[CONTRIBUTING.md](CONTRIBUTING.md)
- 开源协议：[MIT License](LICENSE)（主题热加载与翻译基座沿用 [Omacut / Omarchy App Templates](https://omarchy.org) MIT 协议设计）。
