#include "atlas_knowledge.h"
#include "../probes/hardware_probe.h"
#include "../probes/sys_probe.h"

AtlasKnowledge::AtlasKnowledge(const SysProbe *sys, const HardwareProbe *hw, QObject *parent)
    : QObject(parent), m_sys(sys), m_hw(hw) {}

void AtlasKnowledge::setCurrentTopic(const QString &topic) {
    if (topic.isEmpty() || m_topic == topic)
        return;
    m_topic = topic;
    emit cardChanged();
}

void AtlasKnowledge::refreshLiveBindings() {
    emit cardChanged();
    emit chaptersChanged();
}

QVariantMap AtlasKnowledge::activeCard() const {
    QVariantMap c;
    c["topic"] = m_topic;

    const double memAvail = m_sys ? m_sys->memAvailGiB() : 0.0;
    const double memFree = m_sys ? m_sys->memFreeGiB() : 0.0;
    const double pageCache = m_sys ? m_sys->memPageCacheGiB() : 0.0;
    const double psiCpu = m_sys ? m_sys->psiCpuSome10() : 0.0;
    const double psiMem = m_sys ? m_sys->psiMemFull10() : 0.0;
    const double psiIo = m_sys ? m_sys->psiIoFull10() : 0.0;

    if (m_topic == "pulse.mem") {
        c["titleEn"] = "Why MemAvailable Matters More Than MemFree";
        c["titleZh"] = "为什么可用内存 (MemAvailable) 远比空闲内存 (MemFree) 重要？";
        c["liveEn"] = QString("MemFree: %1 GiB · Reclaimable PageCache: %2 GiB · MemAvailable: %3 GiB")
                          .arg(memFree, 0, 'f', 2).arg(pageCache, 0, 'f', 2).arg(memAvail, 0, 'f', 2);
        c["liveZh"] = QString("物理纯空闲 MemFree：%1 GiB · 页缓存加速池：%2 GiB · 真实可用 MemAvailable：%3 GiB")
                          .arg(memFree, 0, 'f', 2).arg(pageCache, 0, 'f', 2).arg(memAvail, 0, 'f', 2);
        c["mechanismEn"] =
            "Unused RAM is wasted RAM. Linux borrows idle pages for the VFS Page Cache so repeated reads hit DRAM (~80 ns) "
            "instead of NVMe (~60 µs). When an app calls mmap()/malloc(), clean page-cache frames are reclaimed in O(1) "
            "without touching swap. 'RAM Boosters' writing 3 to drop_caches destroy hot working sets and stall the machine.";
        c["mechanismZh"] =
            "空置的 DRAM 是算力浪费。Linux 内核会将空闲物理页借作页缓存（Page Cache），使文件读取命中 80ns 级内存而非 60µs 级闪存。"
            "当程序通过 mmap/brk 申请内存时，干净缓存页可在微秒级无损回收。世俗管家所谓「一键清理内存」(drop_caches) 实则是自毁高速缓存。";
        c["thresholdsEn"] = "Healthy: MemAvailable > 20% and PSI memory.full ≈ 0% · Watch: MemAvailable < 12% or Swap steadily climbing · Never run drop_caches.";
        c["thresholdsZh"] = "稳态：可用内存 > 20% 且内存全停顿 ≈ 0% · 关注：可用内存 < 12% 或 Swap 持续攀升 · 严禁手工写入 drop_caches。";
        c["jumpWorkspace"] = 0;
        c["jumpSubTab"] = 0;
        c["jumpLabelEn"] = "Inspect Memory Anatomy in [1] Pulse →";
        c["jumpLabelZh"] = "直达 [1] 脉象查看五层物理内存解剖 →";
        c["cli"] = "awk '/MemTotal|MemFree|MemAvailable|Cached|AnonPages|Zswap|Slab/' /proc/meminfo";
    } else if (m_topic == "pulse.cpu") {
        c["titleEn"] = "Hybrid Silicon Scheduling (P-Core / E-Core / LP E-Core)";
        c["titleZh"] = "异构大小核硬件拓扑与内核能量感知调度 (EAS)";
        c["liveEn"] = QString("Topology: %1 · P: %2% · E: %3% · LP-E: %4% · Peak %5 GHz")
                          .arg(m_sys ? m_sys->topologySummary() : "")
                          .arg(m_sys ? m_sys->pCoreBusyPct() : 0.0, 0, 'f', 1)
                          .arg(m_sys ? m_sys->eCoreBusyPct() : 0.0, 0, 'f', 1)
                          .arg(m_sys ? m_sys->lpeCoreBusyPct() : 0.0, 0, 'f', 1)
                          .arg(m_sys ? m_sys->maxFreqGHz() : 0.0, 0, 'f', 2);
        c["liveZh"] = QString("本机拓扑：%1 · 性能核 %2% · 能效核 %3% · 低功耗岛 %4% · 峰值 %5 GHz")
                          .arg(m_sys ? m_sys->topologySummary() : "")
                          .arg(m_sys ? m_sys->pCoreBusyPct() : 0.0, 0, 'f', 1)
                          .arg(m_sys ? m_sys->eCoreBusyPct() : 0.0, 0, 'f', 1)
                          .arg(m_sys ? m_sys->lpeCoreBusyPct() : 0.0, 0, 'f', 1)
                          .arg(m_sys ? m_sys->maxFreqGHz() : 0.0, 0, 'f', 2);
        c["mechanismEn"] =
            "Intel Hardware Thread Director (ITD) + Linux EEVDF scheduler classify instruction IPC & background cgroups: "
            "timers and daemons stay on LP-E / E cores so the P-core ring can enter deep C8/C10 power gating, bursting to P-cores only on interactive latency.";
        c["mechanismZh"] =
            "Linux EEVDF 调度器配合硬件线程引导器（ITD），将低占空比守护进程留在 LP-E / E 能效核上运行，使高功耗 P 核簇得以深度休眠（C8/C10），"
            "仅在前台编译或渲染交互爆发时才唤醒性能核。";
        c["thresholdsEn"] = "Idle battery target: P-Cores < 2%, package < 6 W · Sustained P-Core spike at 95°C+: inspect [2] Entities or drop ACPI profile to Balanced.";
        c["thresholdsZh"] = "离电静默理想值：性能核 < 2%、封装功耗 < 6 W · 若性能核持续拉满且温度 > 95°C，请切至 [2] 寻踪定位算力聚簇或调回均衡档。";
        c["jumpWorkspace"] = 0;
        c["jumpSubTab"] = 0;
        c["jumpLabelEn"] = "Observe Per-Core Oscilloscope in [1] Pulse →";
        c["jumpLabelZh"] = "直达 [1] 脉象观测 22 线程异构示波场 →";
        c["cli"] = "lscpu -e=CPU,CORE,MAXMHZ,MINMHZ";
    } else if (m_topic == "entity.coalition") {
        c["titleEn"] = "Cgroup v2 Slices & PSS vs RSS Memory Accounting";
        c["titleZh"] = "Cgroup v2 应用聚簇与 PSS（按比例分摊内存）真相";
        c["liveEn"] = "Every Wayland app, systemd service, and agent lives in a deterministic /sys/fs/cgroup hierarchy.";
        c["liveZh"] = "Omarchy 下每个桌面应用与后台服务都归属于确定的 /sys/fs/cgroup 层级切片。";
        c["mechanismEn"] =
            "Summing RSS across 20 Chromium or Qt processes wildly overcounts shared libc/libQt/GPU pages. "
            "PSS (Proportional Set Size, from /proc/<pid>/smaps_rollup) divides each shared page by its sharer count N, "
            "so summing PSS across a coalition equals its true physical DRAM footprint.";
        c["mechanismZh"] =
            "如果直接把 20 个浏览器子进程的 RSS 相加，共享的 glibc / Qt / Mesa 动态库物理页会被重复计算 20 次！"
            "内核 smaps_rollup 提供的 PSS（按比例驻留集）将每页共享内存除以共享进程数 N，聚合后的 PSS 才是该应用的真实物理内存净占。";
        c["thresholdsEn"] = "Locate port holders with ':5432' or busy mounts with '/mnt/external' · Use SIGSTOP (Freeze) to pause runaway compilers without losing state.";
        c["thresholdsZh"] = "输入 :端口号 可秒查占用进程，输入 /挂载路径 可反查阻碍卸载的句柄 · 遇到后台编译抢占，可用 SIGSTOP 冰冻暂停而不丢状态。";
        c["jumpWorkspace"] = 1;
        c["jumpSubTab"] = 0;
        c["jumpLabelEn"] = "Open Live Coalitions & Reverse Locator in [2] Entities →";
        c["jumpLabelZh"] = "直达 [2] 寻踪检索进程、端口与服务日志 →";
        c["cli"] = "systemd-cgtop --depth=3 -1";
    } else if (m_topic == "trace.flame") {
        c["titleEn"] = "Reading Flame Graphs: X-Axis Is Population, Not Time";
        c["titleZh"] = "火焰图判读心法：横轴是抽样占比，而非时间先后";
        c["liveEn"] = "Wide plateaus at the top edge ('on-CPU leaves') reveal where CPU cycles actually retire.";
        c["liveZh"] = "寻找顶缘宽阔的「平顶山 (Plateau)」——宽度直接对应真实消耗的采样权重。";
        c["mechanismEn"] =
            "1) Y-axis = call stack depth (parent below, callee above). 2) X-axis = alphabetical merge of identical stacks; "
            "width = fraction of samples. 3) Narrow towers mean deep recursion/abstraction, NOT slowness; look for wide leaf frames, "
            "and switch to Off-CPU tracing when latency is high while CPU utilization is low.";
        c["mechanismZh"] =
            "1) 纵轴代表调用栈深度（下父上子）；2) 横轴按字母归并相同调用路径，宽度即采样占比，不代表时间顺序；"
            "3) 当系统卡顿但 CPU 占用很低时，瓶颈必在 Off-CPU（锁竞争、磁盘 I/O、页回收停顿），需切换至 Off-CPU 阻塞剖析。";
        c["thresholdsEn"] = "Double-click any frame to drill down · Right-click to reset · High CPU + lag → On-CPU perf; Low CPU + lag → Off-CPU eBPF.";
        c["thresholdsZh"] = "双击任意栈帧下钻聚焦，右键还原全局 · 高占用卡顿看 On-CPU 采样；低占用却发粘看 Off-CPU eBPF 阻塞栈。";
        c["jumpWorkspace"] = 2;
        c["jumpSubTab"] = 0;
        c["jumpLabelEn"] = "Inspect Interactive Flame Graph in [3] Trace →";
        c["jumpLabelZh"] = "直达 [3] 剖析查看原生交互式火焰图 →";
        c["cli"] = "perf record -F 99 -g -p <PID> -- sleep 10 && perf report --stdio";
    } else if (m_topic == "hw.peripherals") {
        c["titleEn"] = "Zero-Polling udev Netlink & Bus Link Negotiation";
        c["titleZh"] = "内核 KOBJECT_UEVENT 热插拔机制与高速总线降级排雷";
        c["liveEn"] = QString("Active peripheral alerts: %1 · Netlink socket armed at 0.00% idle CPU")
                          .arg(m_hw ? m_hw->peripheralAlertCount() : 0);
        c["liveZh"] = QString("当前外设链路关注项：%1 · Netlink 套接字静默监听中 (0.00% CPU)")
                          .arg(m_hw ? m_hw->peripheralAlertCount() : 0);
        c["mechanismEn"] =
            "When hardware is plugged in, the kernel driver emits a KOBJECT_UEVENT multicast over AF_NETLINK to systemd-udevd "
            "and Keel simultaneously. Checking /sys/bus/usb/devices/*/speed and PCIe current_link_width immediately catches "
            "40 Gbps enclosures silently trapped at 480 Mbps on a charge-only USB-C cable, and Media Controller collapses IPU6's 50 V4L2 subnodes.";
        c["mechanismZh"] =
            "外设插入瞬间，内核总线驱动通过 AF_NETLINK 广播 KOBJECT_UEVENT 事件。通过比对设备描述符能力与实际握手速率（如 USB speed / PCIe current_link_width），"
            "可当场抓出因误插充电线跌回 480Mbps 的高速硬盘盒；同时对 MIPI IPU6 的 50+ 个 V4L2 子节点与双视频元数据节点做拓扑消噪。";
        c["thresholdsEn"] = "USB4 NVMe enclosure should negotiate 20–40 Gb/s · 480 Mb/s indicates a USB 2.0 charging cable · Never unplug mounted NVMe before Safe Eject.";
        c["thresholdsZh"] = "高速外置固态应协商在 10–40 Gb/s；若跌至 480 Mb/s 多为误插纯充电线 · 拔出外置固态前务必先执行安全弹出断电。";
        c["jumpWorkspace"] = 3;
        c["jumpSubTab"] = 1;
        c["jumpLabelEn"] = "Inspect Bus Topology & Live udev Stream in [4B] →";
        c["jumpLabelZh"] = "直达 [4B] 外设拓扑与热插拔黑匣子 →";
        c["cli"] = "udevadm monitor --udev --property";
    } else if (m_topic == "reclaim.btrfs") {
        c["titleEn"] = "Btrfs Copy-on-Write Snapshots & Shader Cache Preservation";
        c["titleZh"] = "Omarchy Btrfs 快照空间锁死原理与热着色器保护";
        c["liveEn"] = "Always update Omarchy via omarchy update (creates an atomic Limine Btrfs snapshot before upgrade).";
        c["liveZh"] = "Omarchy 标准更新流 omarchy update 会在升级前自动创建原子级 Limine Btrfs 快照。";
        c["mechanismEn"] =
            "On Btrfs, files share extents via Copy-on-Write refcounts. Unlinking a 5 GiB file that existed when a snapshot was taken "
            "only drops its refcount from 2 to 1 — disk space frees once old snapshots rotate. Meanwhile, ~/.cache/mesa_shader_cache "
            "and qtshadercache store compiled GPU ISA binaries; preserving them avoids multi-second stutter on app launch.";
        c["mechanismZh"] =
            "在 Btrfs 写时复制（CoW）机制下，若某文件的数据块被历史快照引用，执行 rm 仅将引用计数从 2 减为 1，物理空间须待旧快照轮转后才释放。"
            "同时，Mesa 与 Qt 着色器缓存保存了本机 GPU 预编译机器码，保护它们能避免桌面与大型应用启动重编卡顿。";
        c["thresholdsEn"] = "Keep 2 pacman rollback versions (paccache -rk2) · Vacuum journal to 14d · Always protect ~/.cache/mesa_shader_cache* and qtshadercache*.";
        c["thresholdsZh"] = "Pacman 保留最近 2 版供秒级回滚 · 日志保留 14 天 · 任何清理策略都必须显式跳过 Mesa 与 Qt 热着色器缓存。";
        c["jumpWorkspace"] = 4;
        c["jumpSubTab"] = 0;
        c["jumpLabelEn"] = "Open Btrfs-Aware Curator & Disk Lens in [5] Reclaim →";
        c["jumpLabelZh"] = "直达 [5] 清源查看三级可逆清理与目录透视镜 →";
        c["cli"] = "btrfs filesystem df / && omarchy snapshot --help";
    } else {
        // Default: pulse.psi
        c["titleEn"] = "Linux Pressure Stall Information (PSI): Measuring Pain, Not Busyness";
        c["titleZh"] = "Linux 压力停顿指标 (PSI)：度量“真实排队之痛”而非单纯忙碌度";
        c["liveEn"] = QString("10s Stalls — CPU some: %1% · Memory full: %2% · I/O full: %3%")
                          .arg(psiCpu, 0, 'f', 2).arg(psiMem, 0, 'f', 2).arg(psiIo, 0, 'f', 2);
        c["liveZh"] = QString("近 10 秒停顿率 —— CPU 排队：%1% · 内存全停顿：%2% · I/O 全停顿：%3%")
                          .arg(psiCpu, 0, 'f', 2).arg(psiMem, 0, 'f', 2).arg(psiIo, 0, 'f', 2);
        c["mechanismEn"] =
            "100% CPU utilization can still feel buttery smooth if batch threads yield immediately, whereas 30% CPU feels frozen "
            "during swap thrashing. PSI (/proc/pressure/*) directly measures the % of wall-clock time runnable tasks were stalled "
            "waiting on CPU (some), page reclaim (memory.full), or NVMe completion (io.full).";
        c["mechanismZh"] =
            "传统负载均值（Load Average）把运行态与磁盘睡眠混为一谈。Linux 内核 PSI 直接在调度器层面计量壁钟时间内任务被迫停顿等待的比例："
            "some 代表至少一个线程受阻，full 代表所有非空闲线程同时停摆——这才是用户肉眼可感知掉帧与卡顿的黄金判据。";
        c["thresholdsEn"] = "Nominal: all < 2% · Watch: CPU some > 15% or I/O full > 8% · Action: Memory full > 5% (active reclaim thrashing).";
        c["thresholdsZh"] = "稳态：三项均 < 2% · 关注：CPU 排队 > 15% 或 I/O 全停顿 > 8% · 处置：内存全停顿 > 5%（已进入抖动回收）。";
        c["jumpWorkspace"] = 0;
        c["jumpSubTab"] = 0;
        c["jumpLabelEn"] = "Monitor Live PSI Bars in [1] Pulse →";
        c["jumpLabelZh"] = "直达 [1] 脉象监测实时 PSI 停顿曲线 →";
        c["cli"] = "head -n 2 /proc/pressure/{cpu,memory,io}";
    }

    return c;
}

QVariantList AtlasKnowledge::chapters() const {
    QVariantList list;
    auto add = [&](const QString &topic, const QString &tag,
                   const QString &titleEn, const QString &titleZh,
                   const QString &shortEn, const QString &shortZh,
                   const QString &subEn, const QString &subZh,
                   const QString &liveEn, const QString &liveZh) {
        QVariantMap m;
        m["topic"] = topic;
        m["tag"] = tag;
        m["titleEn"] = titleEn;
        m["titleZh"] = titleZh;
        m["shortTitleEn"] = shortEn;
        m["shortTitleZh"] = shortZh;
        m["subEn"] = subEn;
        m["subZh"] = subZh;
        m["liveMetricEn"] = liveEn;
        m["liveMetricZh"] = liveZh;
        list.push_back(m);
    };

    const QString psiStr = m_sys ? QString("CPU %1% · MEM %2% · IO %3%")
                                       .arg(m_sys->psiCpuSome10(), 0, 'f', 1)
                                       .arg(m_sys->psiMemFull10(), 0, 'f', 1)
                                       .arg(m_sys->psiIoFull10(), 0, 'f', 1)
                                 : "";
    add("pulse.psi", "SCHED × PSI",
        "1. Pressure Stall Information vs Load Average",
        "一、从 Load Average 到 PSI：如何一眼定性系统卡顿",
        "1. PSI vs Load Average",
        "一、PSI 与系统卡顿定性",
        "Distinguishing healthy saturation from runqueue, reclaim, and block stalls",
        "区分“算力跑满但流畅”与“内存回收 / 磁盘队列导致的真卡顿”",
        psiStr, psiStr);

    add("pulse.mem", "MM × VFS",
        "2. The Linux Memory Illusion & Page Cache Contract",
        "二、Linux 内存幻象：页缓存、匿名页、Zswap 与 Slab",
        "2. Linux Memory & Page Cache",
        "二、内存解剖与页缓存真相",
        "Why free RAM stays low on healthy desktops and why drop_caches hurts",
        "看懂你机器此刻的 5 层物理内存去向，彻底告别伪清理误区",
        m_sys ? QString("Avail %1 / %2 GiB").arg(m_sys->memAvailGiB(), 0, 'f', 1).arg(m_sys->memTotalGiB(), 0, 'f', 1) : "",
        m_sys ? QString("可用 %1 / %2 GiB").arg(m_sys->memAvailGiB(), 0, 'f', 1).arg(m_sys->memTotalGiB(), 0, 'f', 1) : "");

    add("pulse.cpu", "SILICON × EEVDF",
        "3. Hybrid Core Topology & Laptop C-State Residency",
        "三、异构大小核 (P / E / LP-E) 调度与现代笔记本能效",
        "3. Hybrid Silicon & C-States",
        "三、异构大小核与笔记本能效",
        "How EEVDF + Thread Director balance burst IPC against battery watts",
        "观测线程如何在性能核、能效核与低功耗岛之间协同迁徙",
        m_sys ? m_sys->topologySummary() : "",
        m_sys ? m_sys->topologySummary() : "");

    add("entity.coalition", "CGROUP V2 × IPC",
        "4. Anatomy of an Omarchy 4.5 Session (uwsm → Hyprland → Quickshell)",
        "四、Omarchy 4.5 桌面会话全栈解剖：从 Cgroup 切片到四层合成器",
        "4. Omarchy Session & Cgroup v2",
        "四、Omarchy 会话与 Cgroup 切片",
        "Mapping windows, wlr-layer-shell layers, systemd units, and PSS memory",
        "贯通 uwsm 会话、Hyprland IPC、Quickshell 单进程插件与真实 PSS 账本",
        m_sys ? m_sys->desktopPosture() : "",
        m_sys ? m_sys->desktopPosture() : "");

    add("hw.peripherals", "NETLINK × PCIe",
        "5. Peripheral Buses: USB4 Tunneling, I2C-HID & V4L2 Media Graphs",
        "五、外设总线透视：USB4 隧道、I2C 触控自愈与相机节点聚合",
        "5. USB4, I2C-HID & V4L2 Buses",
        "五、外设总线与热插拔透视",
        "Zero-polling KOBJECT_UEVENT mechanics and silent cable bottleneck detection",
        "理解一次热插拔背后的内核事件流、480Mbps 线材陷阱与隐私句柄追踪",
        m_hw ? QString("%1 devices").arg(m_hw->peripherals().size()) : "",
        m_hw ? QString("纳管 %1 项外设").arg(m_hw->peripherals().size()) : "");

    const QString fsUpper = m_sys ? m_sys->rootFsType().toUpper() : "BTRFS";
    add("reclaim.btrfs", "BTRFS × LIMINE",
        "6. Safe Arch/Omarchy Stewardship: Atomic Updates & CoW Storage",
        "六、Omarchy 运维正道：omarchy update、Btrfs 快照与无损清源",
        "6. Atomic Updates & Btrfs CoW",
        "六、快照升级与 Btrfs 无损清源",
        "Why bare pacman -Syu is blocked and how CoW refcounts govern free space",
        "掌握快照护航升级、崩溃符号化取证 (debuginfod) 与高信噪比存储治理",
        fsUpper, fsUpper);

    return list;
}
