#include "sys_probe.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <set>
#include <sys/statvfs.h>
#include <unistd.h>

namespace {

int openRo(const QString &path) {
    return ::open(path.toLocal8Bit().constData(), O_RDONLY | O_CLOEXEC);
}

QString readOneLine(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readLine()).trimmed();
}

double parsePsiSomeOrFull(const char *buf, const char *kind) {
    const char *line = ::strstr(buf, kind);
    if (!line)
        return 0.0;
    const char *avg = ::strstr(line, "avg10=");
    return avg ? ::strtod(avg + 6, nullptr) : 0.0;
}

} // namespace

SysProbe::SysProbe(QObject *parent) : QObject(parent) {
    m_fdStat = openRo("/proc/stat");
    m_fdLoad = openRo("/proc/loadavg");
    m_fdMem = openRo("/proc/meminfo");
    m_fdPsiCpu = openRo("/proc/pressure/cpu");
    m_fdPsiMem = openRo("/proc/pressure/memory");
    m_fdPsiIo = openRo("/proc/pressure/io");
    m_fdDisk = openRo("/proc/diskstats");
    m_fdNet = openRo("/proc/net/dev");
    m_fdSelfStat = openRo("/proc/self/stat");
    m_fdSelfStatm = openRo("/proc/self/statm");
    m_fdRapl = openRo("/sys/class/powercap/intel-rapl:0/energy_uj");

    initTopologyAndSensors();
    sample();
}

SysProbe::~SysProbe() {
    for (int fd : {m_fdStat, m_fdLoad, m_fdMem, m_fdPsiCpu, m_fdPsiMem, m_fdPsiIo,
                   m_fdDisk, m_fdNet, m_fdSelfStat, m_fdSelfStatm, m_fdCpuTemp,
                   m_fdNvmeTemp, m_fdFan, m_fdBatCap, m_fdBatPower, m_fdBatStatus, m_fdAcOnline, m_fdRapl}) {
        if (fd >= 0)
            ::close(fd);
    }
}

ssize_t SysProbe::preadFd(int fd, char *buf, size_t cap) {
    if (fd < 0)
        return -1;
    ++m_readCounter;
    ssize_t n = ::pread(fd, buf, cap - 1, 0);
    if (n < 0)
        return -1;
    buf[n] = '\0';
    return n;
}

void SysProbe::initTopologyAndSensors() {
    QFile cpuinfo("/proc/cpuinfo");
    if (cpuinfo.open(QIODevice::ReadOnly)) {
        for (const QByteArray &raw : cpuinfo.readAll().split('\n')) {
            const QString line = QString::fromUtf8(raw);
            if (line.startsWith("model name")) {
                const int colon = line.indexOf(':');
                if (colon > 0) {
                    m_cpuModel = line.mid(colon + 1).trimmed();
                    break;
                }
            }
        }
    }

    int ncpu = static_cast<int>(::sysconf(_SC_NPROCESSORS_ONLN));
    if (ncpu < 1)
        ncpu = 1;

    std::vector<long> maxKHz(ncpu, 0);
    std::set<long> buckets;
    for (int i = 0; i < ncpu; ++i) {
        const long khz = readOneLine(QString("/sys/devices/system/cpu/cpu%1/cpufreq/cpuinfo_max_freq").arg(i)).toLong();
        maxKHz[i] = khz;
        if (khz > 0)
            buckets.insert((khz + 150000) / 300000); // Quantize within 300 MHz bands so Turbo boost bins group together
    }

    m_cpuTiers.assign(ncpu, TierP);
    m_prevCoreCpu.resize(ncpu);
    m_coreRings.assign(ncpu, std::vector<double>(36, 0.0));

    int pCount = 0, eCount = 0, lpeCount = 0;
    if (buckets.size() >= 3) {
        m_hasHybrid = true;
        m_hasLpe = true;
        const long lowBand = *buckets.begin();
        const long highBand = *buckets.rbegin();
        for (int i = 0; i < ncpu; ++i) {
            const long b = (maxKHz[i] + 150000) / 300000;
            if (b >= highBand - 1 && maxKHz[i] >= (*buckets.rbegin() * 300000 - 450000)) {
                m_cpuTiers[i] = TierP;
                ++pCount;
            } else if (b == lowBand) {
                m_cpuTiers[i] = TierLPE;
                ++lpeCount;
            } else {
                m_cpuTiers[i] = TierE;
                ++eCount;
            }
        }
        m_topologySummary = QString("%1P · %2E · %3 LP-E (%4T)").arg(pCount).arg(eCount).arg(lpeCount).arg(ncpu);
    } else if (buckets.size() == 2) {
        m_hasHybrid = true;
        const long lowBand = *buckets.begin();
        for (int i = 0; i < ncpu; ++i) {
            const long b = (maxKHz[i] + 150000) / 300000;
            if (b == lowBand) {
                m_cpuTiers[i] = TierE;
                ++eCount;
            } else {
                m_cpuTiers[i] = TierP;
                ++pCount;
            }
        }
        m_topologySummary = QString("%1P · %2E (%3T)").arg(pCount).arg(eCount).arg(ncpu);
    } else {
        m_topologySummary = QString("%1 Threads").arg(ncpu);
    }

    QFile mounts("/proc/mounts");
    if (mounts.open(QIODevice::ReadOnly)) {
        for (const QByteArray &raw : mounts.readAll().split('\n')) {
            const QStringList parts = QString::fromUtf8(raw).split(' ', Qt::SkipEmptyParts);
            if (parts.size() >= 3 && parts[1] == "/" && parts[2] != "rootfs") {
                m_rootFsType = parts[2];
            }
        }
    }

    QDir hwmonDir("/sys/class/hwmon");
    for (const QString &entry : hwmonDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = hwmonDir.filePath(entry);
        const QString name = readOneLine(base + "/name");
        if ((name.contains("coretemp") || name.contains("k10temp") || name.contains("zenpower") || name.contains("cpu"))
            && m_fdCpuTemp < 0 && QFileInfo::exists(base + "/temp1_input")) {
            m_fdCpuTemp = openRo(base + "/temp1_input");
        } else if (name == "nvme" && m_fdNvmeTemp < 0 && QFileInfo::exists(base + "/temp1_input")) {
            m_fdNvmeTemp = openRo(base + "/temp1_input");
        } else if (name.contains("fan") || QFileInfo::exists(base + "/fan1_input")) {
            if (m_fdFan < 0 && QFileInfo::exists(base + "/fan1_input"))
                m_fdFan = openRo(base + "/fan1_input");
        }
    }
    if (m_fdCpuTemp < 0) {
        for (const QString &entry : hwmonDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QString cand = hwmonDir.filePath(entry) + "/temp1_input";
            if (QFileInfo::exists(cand)) {
                m_fdCpuTemp = openRo(cand);
                break;
            }
        }
    }

    QDir psDir("/sys/class/power_supply");
    for (const QString &entry : psDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = psDir.filePath(entry);
        const QString type = readOneLine(base + "/type");
        if (type == "Battery" && m_fdBatCap < 0) {
            m_hasBattery = true;
            m_fdBatCap = openRo(base + "/capacity");
            if (QFileInfo::exists(base + "/power_now"))
                m_fdBatPower = openRo(base + "/power_now");
            if (QFileInfo::exists(base + "/status"))
                m_fdBatStatus = openRo(base + "/status");
        } else if ((type == "Mains" || type == "USB") && m_fdAcOnline < 0 && QFileInfo::exists(base + "/online")) {
            m_fdAcOnline = openRo(base + "/online");
        }
    }
}

SysProbe::CoreTier SysProbe::tierForCpu(int cpu) const {
    if (cpu >= 0 && cpu < static_cast<int>(m_cpuTiers.size()))
        return m_cpuTiers[cpu];
    return TierP;
}

QString SysProbe::tierLabelForCpu(int cpu) const {
    if (!m_hasHybrid)
        return "C";
    switch (tierForCpu(cpu)) {
    case TierP: return "P";
    case TierE: return "E";
    case TierLPE: return "LP-E";
    }
    return "C";
}

void SysProbe::sample() {
    m_readCounter = 0;
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const double dtSec = (m_prevTickMs > 0 && nowMs > m_prevTickMs) ? (nowMs - m_prevTickMs) / 1000.0 : 1.0;

    char buf[16384];

    // 1. CPU per-thread jiffies
    if (preadFd(m_fdStat, buf, sizeof(buf)) > 0) {
        double pSum = 0.0, eSum = 0.0, lpeSum = 0.0;
        int pN = 0, eN = 0, lpeN = 0;
        QVariantList series;
        series.reserve(static_cast<int>(m_cpuTiers.size()));

        char *save = nullptr;
        for (char *line = ::strtok_r(buf, "\n", &save); line; line = ::strtok_r(nullptr, "\n", &save)) {
            if (::strncmp(line, "cpu", 3) != 0)
                break;
            unsigned long long user = 0, nice = 0, sys = 0, idle = 0, iow = 0, irq = 0, sirq = 0, steal = 0;
            if (line[3] == ' ') {
                if (::sscanf(line + 4, "%llu %llu %llu %llu %llu %llu %llu %llu",
                             &user, &nice, &sys, &idle, &iow, &irq, &sirq, &steal) >= 4) {
                    const unsigned long long tot = user + nice + sys + idle + iow + irq + sirq + steal;
                    const unsigned long long idl = idle + iow;
                    if (m_prevTotalCpu.total > 0 && tot > m_prevTotalCpu.total) {
                        const double dTot = static_cast<double>(tot - m_prevTotalCpu.total);
                        const double dIdl = static_cast<double>(idl - m_prevTotalCpu.idle);
                        m_cpuBusyPct = std::clamp(((dTot - dIdl) / dTot) * 100.0, 0.0, 100.0);
                    }
                    m_prevTotalCpu = {tot, idl};
                }
            } else {
                int idx = ::atoi(line + 3);
                const char *sp = ::strchr(line, ' ');
                if (sp && idx >= 0 && idx < static_cast<int>(m_prevCoreCpu.size())) {
                    if (::sscanf(sp + 1, "%llu %llu %llu %llu %llu %llu %llu %llu",
                                 &user, &nice, &sys, &idle, &iow, &irq, &sirq, &steal) >= 4) {
                        const unsigned long long tot = user + nice + sys + idle + iow + irq + sirq + steal;
                        const unsigned long long idl = idle + iow;
                        double busy = 0.0;
                        if (m_prevCoreCpu[idx].total > 0 && tot > m_prevCoreCpu[idx].total) {
                            const double dTot = static_cast<double>(tot - m_prevCoreCpu[idx].total);
                            const double dIdl = static_cast<double>(idl - m_prevCoreCpu[idx].idle);
                            busy = std::clamp(((dTot - dIdl) / dTot) * 100.0, 0.0, 100.0);
                        }
                        m_prevCoreCpu[idx] = {tot, idl};
                        auto &ring = m_coreRings[idx];
                        ring.erase(ring.begin());
                        ring.push_back(busy);

                        if (m_cpuTiers[idx] == TierP) { pSum += busy; ++pN; }
                        else if (m_cpuTiers[idx] == TierE) { eSum += busy; ++eN; }
                        else { lpeSum += busy; ++lpeN; }

                        QVariantList trace;
                        trace.reserve(static_cast<int>(ring.size()));
                        for (double v : ring)
                            trace.push_back(v);

                        QVariantMap item;
                        item["cpu"] = idx;
                        item["tier"] = tierLabelForCpu(idx);
                        item["busy"] = busy;
                        item["trace"] = trace;
                        item["samples"] = std::min<int>(static_cast<int>(ring.size()), std::max(1, m_sampleTicks + 1));
                        series.push_back(item);
                    }
                }
            }
        }
        m_pCoreBusyPct = pN > 0 ? pSum / pN : 0.0;
        m_eCoreBusyPct = eN > 0 ? eSum / eN : 0.0;
        m_lpeCoreBusyPct = lpeN > 0 ? lpeSum / lpeN : 0.0;
        m_threadSeries = series;

        m_cpuHistory.push_back(m_cpuBusyPct);
        while (m_cpuHistory.size() > 60)
            m_cpuHistory.removeFirst();
    }

    // Peak scaling_cur_freq across up to 4 representative cores (low syscall count)
    double peakKHz = 0.0;
    const int step = std::max(1, static_cast<int>(m_cpuTiers.size()) / 4);
    for (int i = 0; i < static_cast<int>(m_cpuTiers.size()); i += step) {
        char fbuf[64];
        const QString fpath = QString("/sys/devices/system/cpu/cpu%1/cpufreq/scaling_cur_freq").arg(i);
        int ffd = openRo(fpath);
        if (ffd >= 0) {
            if (preadFd(ffd, fbuf, sizeof(fbuf)) > 0)
                peakKHz = std::max(peakKHz, ::strtod(fbuf, nullptr));
            ::close(ffd);
        }
    }
    m_maxFreqGHz = peakKHz / 1e6;

    // 2. Load average
    if (preadFd(m_fdLoad, buf, sizeof(buf)) > 0)
        ::sscanf(buf, "%lf %lf %lf", &m_load1, &m_load5, &m_load15);

    // 3. Linux Pressure Stall Information (PSI)
    if (preadFd(m_fdPsiCpu, buf, sizeof(buf)) > 0)
        m_psiCpuSome10 = parsePsiSomeOrFull(buf, "some");
    if (preadFd(m_fdPsiMem, buf, sizeof(buf)) > 0) {
        m_psiMemSome10 = parsePsiSomeOrFull(buf, "some");
        m_psiMemFull10 = parsePsiSomeOrFull(buf, "full");
    }
    if (preadFd(m_fdPsiIo, buf, sizeof(buf)) > 0) {
        m_psiIoSome10 = parsePsiSomeOrFull(buf, "some");
        m_psiIoFull10 = parsePsiSomeOrFull(buf, "full");
    }

    // 4. Memory anatomy
    if (preadFd(m_fdMem, buf, sizeof(buf)) > 0) {
        unsigned long long total = 0, freeMem = 0, avail = 0, buffers = 0, cached = 0;
        unsigned long long anon = 0, slab = 0, zswap = 0, swapTot = 0, swapFree = 0;
        char *save = nullptr;
        for (char *line = ::strtok_r(buf, "\n", &save); line; line = ::strtok_r(nullptr, "\n", &save)) {
            unsigned long long v = 0;
            if (::sscanf(line, "MemTotal: %llu kB", &v) == 1) total = v;
            else if (::sscanf(line, "MemFree: %llu kB", &v) == 1) freeMem = v;
            else if (::sscanf(line, "MemAvailable: %llu kB", &v) == 1) avail = v;
            else if (::sscanf(line, "Buffers: %llu kB", &v) == 1) buffers = v;
            else if (::sscanf(line, "Cached: %llu kB", &v) == 1) cached = v;
            else if (::sscanf(line, "AnonPages: %llu kB", &v) == 1) anon = v;
            else if (::sscanf(line, "Slab: %llu kB", &v) == 1) slab = v;
            else if (::sscanf(line, "Zswap: %llu kB", &v) == 1) zswap = v;
            else if (::sscanf(line, "SwapTotal: %llu kB", &v) == 1) swapTot = v;
            else if (::sscanf(line, "SwapFree: %llu kB", &v) == 1) swapFree = v;
        }
        constexpr double kGiB = 1.0 / (1024.0 * 1024.0);
        m_memTotalGiB = total * kGiB;
        m_memFreeGiB = freeMem * kGiB;
        m_memAvailGiB = avail * kGiB;
        m_memAnonGiB = anon * kGiB;
        m_memPageCacheGiB = (buffers + cached) * kGiB;
        m_memSlabGiB = slab * kGiB;
        m_memZswapGiB = zswap * kGiB;
        m_swapTotalGiB = swapTot * kGiB;
        m_swapUsedGiB = (swapTot > swapFree ? (swapTot - swapFree) : 0ULL) * kGiB;
    }

    // 5. Disk throughput & root space
    if (preadFd(m_fdDisk, buf, sizeof(buf)) > 0) {
        unsigned long long rSec = 0, wSec = 0;
        char *save = nullptr;
        for (char *line = ::strtok_r(buf, "\n", &save); line; line = ::strtok_r(nullptr, "\n", &save)) {
            char dev[64];
            unsigned long long rd = 0, wr = 0;
            if (::sscanf(line, " %*d %*d %63s %*u %*u %llu %*u %*u %*u %llu", dev, &rd, &wr) == 3) {
                // Count whole NVMe/SATA block devices only (nvme0n1, sda), not partitions
                const bool wholeNvme = (::strncmp(dev, "nvme", 4) == 0 && ::strchr(dev, 'p') == nullptr);
                const bool wholeSd = (::strncmp(dev, "sd", 2) == 0 && ::strlen(dev) == 3);
                if (wholeNvme || wholeSd) {
                    rSec += rd;
                    wSec += wr;
                }
            }
        }
        if (m_prevTickMs > 0 && rSec >= m_prevDiskReadSec && wSec >= m_prevDiskWriteSec) {
            m_diskReadMBs = ((rSec - m_prevDiskReadSec) * 512.0) / (1024.0 * 1024.0 * dtSec);
            m_diskWriteMBs = ((wSec - m_prevDiskWriteSec) * 512.0) / (1024.0 * 1024.0 * dtSec);
        }
        m_prevDiskReadSec = rSec;
        m_prevDiskWriteSec = wSec;
    }

    struct statvfs vfs {};
    if (::statvfs("/", &vfs) == 0 && vfs.f_blocks > 0) {
        constexpr double kGiB = 1.0 / (1024.0 * 1024.0 * 1024.0);
        m_rootTotalGiB = static_cast<double>(vfs.f_blocks) * vfs.f_frsize * kGiB;
        m_rootFreeGiB = static_cast<double>(vfs.f_bavail) * vfs.f_frsize * kGiB;
        m_rootUsedGiB = std::max(0.0, m_rootTotalGiB - m_rootFreeGiB);
    }

    // 6. Network throughput & tunnel posture
    if (preadFd(m_fdNet, buf, sizeof(buf)) > 0) {
        unsigned long long rx = 0, tx = 0;
        QStringList tunnels;
        char *save = nullptr;
        for (char *line = ::strtok_r(buf, "\n", &save); line; line = ::strtok_r(nullptr, "\n", &save)) {
            char *colon = ::strchr(line, ':');
            if (!colon)
                continue;
            *colon = '\0';
            const QString iface = QString::fromUtf8(line).trimmed();
            if (iface == "lo")
                continue;
            unsigned long long rB = 0, tB = 0;
            if (::sscanf(colon + 1, " %llu %*u %*u %*u %*u %*u %*u %*u %llu", &rB, &tB) == 2) {
                if (iface.startsWith("Mihomo") || iface.startsWith("utun") || iface.startsWith("tun")
                    || iface.startsWith("tailscale") || iface.startsWith("wg")) {
                    tunnels.push_back(iface);
                } else {
                    rx += rB;
                    tx += tB;
                }
            }
        }
        if (m_prevTickMs > 0 && rx >= m_prevNetRxBytes && tx >= m_prevNetTxBytes) {
            m_netRxMBs = (rx - m_prevNetRxBytes) / (1024.0 * 1024.0 * dtSec);
            m_netTxMBs = (tx - m_prevNetTxBytes) / (1024.0 * 1024.0 * dtSec);
        }
        m_prevNetRxBytes = rx;
        m_prevNetTxBytes = tx;
        m_activeTunnel = tunnels.join(", ");
    }

    // 7. Power, battery, thermals & desktop stack
    char sbuf[128];
    if (preadFd(m_fdAcOnline, sbuf, sizeof(sbuf)) > 0)
        m_acOnline = (::atoi(sbuf) == 1);
    if (preadFd(m_fdBatCap, sbuf, sizeof(sbuf)) > 0)
        m_batteryPct = ::atoi(sbuf);
    if (preadFd(m_fdBatStatus, sbuf, sizeof(sbuf)) > 0)
        m_batteryStatus = QString::fromUtf8(sbuf).trimmed();
    if (preadFd(m_fdBatPower, sbuf, sizeof(sbuf)) > 0)
        m_powerWatts = ::atoll(sbuf) / 1e6;
    if (m_fdRapl >= 0 && preadFd(m_fdRapl, sbuf, sizeof(sbuf)) > 0) {
        const unsigned long long uj = ::strtoull(sbuf, nullptr, 10);
        if (m_prevTickMs > 0 && uj > m_prevRaplUj && m_powerWatts <= 0.01)
            m_powerWatts = (uj - m_prevRaplUj) / (1e6 * dtSec);
        m_prevRaplUj = uj;
    }

    if (m_hasBattery) {
        if (m_batteryStatus == "Discharging" && m_powerWatts >= 0.5) {
            m_powerBriefEn = QString("BAT %1% · -%2 W").arg(m_batteryPct).arg(m_powerWatts, 0, 'f', 1);
            m_powerBriefZh = m_powerBriefEn;
        } else if (m_batteryStatus == "Charging" && m_powerWatts >= 1.0) {
            m_powerBriefEn = QString("AC %1% · +%2 W").arg(m_batteryPct).arg(m_powerWatts, 0, 'f', 1);
            m_powerBriefZh = m_powerBriefEn;
        } else if (m_acOnline) {
            const bool maintained = (m_batteryStatus == "Full" || m_batteryStatus == "Not charging" || m_batteryPct >= 95);
            m_powerBriefEn = maintained ? QString("AC %1% · Full").arg(m_batteryPct) : QString("AC %1%").arg(m_batteryPct);
            m_powerBriefZh = maintained ? QString("AC %1% · 满充").arg(m_batteryPct) : QString("AC %1%").arg(m_batteryPct);
        } else {
            m_powerBriefEn = QString("BAT %1%").arg(m_batteryPct);
            m_powerBriefZh = m_powerBriefEn;
        }
    } else {
        m_powerBriefEn.clear();
        m_powerBriefZh.clear();
    }
    if (preadFd(m_fdCpuTemp, sbuf, sizeof(sbuf)) > 0)
        m_cpuTempC = ::atoll(sbuf) / 1000.0;
    if (preadFd(m_fdNvmeTemp, sbuf, sizeof(sbuf)) > 0)
        m_nvmeTempC = ::atoll(sbuf) / 1000.0;
    if (preadFd(m_fdFan, sbuf, sizeof(sbuf)) > 0)
        m_fanRpm = ::atoi(sbuf);

    const bool hasHypr = !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE");
    const bool hasOwe = QFileInfo::exists(qEnvironmentVariable("XDG_RUNTIME_DIR") + "/owe/owed.sock");
    m_desktopPosture = QString("%1 · Quickshell%2")
                           .arg(hasHypr ? "Hyprland" : "Wayland")
                           .arg(hasOwe ? " · OWE" : "");

    // 8. Keel self-footprint (CPU%, RSS, USS)
    if (preadFd(m_fdSelfStat, sbuf, sizeof(sbuf)) > 0) {
        const char *rparen = ::strrchr(sbuf, ')');
        if (rparen) {
            unsigned long utime = 0, stime = 0;
            if (::sscanf(rparen + 2, "%*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu", &utime, &stime) == 2) {
                const unsigned long long ticks = utime + stime;
                const long clk = ::sysconf(_SC_CLK_TCK);
                if (m_prevTickMs > 0 && ticks >= m_prevSelfTicks && clk > 0) {
                    m_selfCpuPct = ((ticks - m_prevSelfTicks) / static_cast<double>(clk) / dtSec) * 100.0;
                }
                m_prevSelfTicks = ticks;
            }
        }
    }
    if (preadFd(m_fdSelfStatm, sbuf, sizeof(sbuf)) > 0) {
        unsigned long resident = 0, shared = 0;
        if (::sscanf(sbuf, "%*u %lu %lu", &resident, &shared) == 2) {
            const double pageMiB = ::sysconf(_SC_PAGESIZE) / (1024.0 * 1024.0);
            m_selfRssMiB = resident * pageMiB;
            m_selfUssMiB = (resident > shared ? (resident - shared) : 0UL) * pageMiB;
        }
    }
    m_selfReadsPerTick = m_readCounter;
    if (m_prevTickMs > 0)
        ++m_sampleTicks;
    m_prevTickMs = nowMs;

    // 9. Exception-first synthesis with thermal hysteresis (suppresses 1-2s Intel Turbo burst false alarms!)
    if (m_cpuTempEma <= 0.1)
        m_cpuTempEma = m_cpuTempC;
    else
        m_cpuTempEma = m_cpuTempEma * 0.65 + m_cpuTempC * 0.35;

    if (m_cpuTempC >= 95.0)
        ++m_hotActionStreak;
    else if (m_cpuTempC < 90.0)
        m_hotActionStreak = 0;

    if (m_cpuTempC >= 86.0)
        ++m_hotWatchStreak;
    else if (m_cpuTempC < 80.0)
        m_hotWatchStreak = 0;

    const bool sustainedThermalAction = (m_hotActionStreak >= 5) || (m_cpuTempEma >= 95.0 && m_psiCpuSome10 >= 5.0);
    const bool sustainedThermalWatch = (m_hotWatchStreak >= 4) || (m_cpuTempEma >= 88.0 && m_cpuBusyPct >= 40.0);

    if (m_psiMemFull10 >= 10.0 || m_memAvailGiB < 1.5 || m_rootFreeGiB < 8.0 || sustainedThermalAction) {
        m_level = "action";
    } else if (m_psiCpuSome10 >= 15.0 || m_psiIoFull10 >= 8.0 || m_psiMemSome10 >= 5.0
               || m_memAvailGiB < 3.5 || m_rootFreeGiB < 20.0 || sustainedThermalWatch) {
        m_level = "watch";
    } else {
        m_level = "nominal";
    }

    if (m_level == "nominal") {
        m_suggestedWorkspace = 1;
        m_headlineEn = QString("Nominal · %1 threads calm · %2 GiB available")
                           .arg(logicalCores())
                           .arg(m_memAvailGiB, 0, 'f', 1);
        m_headlineZh = QString("稳态 · %1 逻辑核心平顺 · 可用内存 %2 GiB")
                           .arg(logicalCores())
                           .arg(m_memAvailGiB, 0, 'f', 1);
        const bool showWatts = (m_batteryStatus == "Discharging" && m_powerWatts >= 0.5)
                               || (m_batteryStatus == "Charging" && m_powerWatts >= 1.0)
                               || (!m_hasBattery && m_powerWatts >= 1.0);
        const QString wattSuffix = showWatts
                                       ? QString(" · %1%2 W")
                                             .arg(m_batteryStatus == "Charging" ? "+" : (m_batteryStatus == "Discharging" ? "-" : ""))
                                             .arg(m_powerWatts, 0, 'f', 1)
                                       : QString();
        m_detailEn = QString("Zero pressure stalls · %1 GiB reclaimable page cache accelerating I/O · %2°C%3")
                         .arg(m_memPageCacheGiB, 0, 'f', 1)
                         .arg(m_cpuTempC, 0, 'f', 0)
                         .arg(wattSuffix);
        m_detailZh = QString("全子系统零压力停顿 · 含 %1 GiB 页缓存加速池（无需清理）· 核心 %2°C%3")
                         .arg(m_memPageCacheGiB, 0, 'f', 1)
                         .arg(m_cpuTempC, 0, 'f', 0)
                         .arg(wattSuffix);
    } else if (m_psiMemFull10 >= 5.0 || m_memAvailGiB < 3.5) {
        m_suggestedWorkspace = 1;
        m_headlineEn = QString("Memory reclaim stall (%1% PSI) · %2 GiB available")
                           .arg(m_psiMemFull10, 0, 'f', 1)
                           .arg(m_memAvailGiB, 0, 'f', 1);
        m_headlineZh = QString("内存回收引发停顿 (PSI %1%) · 剩余可用 %2 GiB")
                           .arg(m_psiMemFull10, 0, 'f', 1)
                           .arg(m_memAvailGiB, 0, 'f', 1);
        m_detailEn = "Open Entities [2] to inspect top PSS coalitions or freeze background builders.";
        m_detailZh = "建议按 [2] 进入「寻踪」定位高 PSS 内存聚簇，或临时冰冻后台重型编译任务。";
    } else if (m_psiIoFull10 >= 8.0) {
        m_suggestedWorkspace = 2;
        m_headlineEn = QString("Storage I/O stall (%1% full PSI) · Write %2 MB/s")
                           .arg(m_psiIoFull10, 0, 'f', 1)
                           .arg(m_diskWriteMBs, 0, 'f', 1);
        m_headlineZh = QString("磁盘 I/O 队列阻塞 (PSI %1%) · 写入 %2 MB/s")
                           .arg(m_psiIoFull10, 0, 'f', 1)
                           .arg(m_diskWriteMBs, 0, 'f', 1);
        m_detailEn = "Threads are sleeping on block completion; inspect I/O writers in [2] or Off-CPU trace in [3].";
        m_detailZh = "线程正在等待块设备落盘完成；可在 [2] 排查高写入进程或在 [3] 捕获 Off-CPU 阻塞栈。";
    } else if (m_rootFreeGiB < 20.0) {
        m_suggestedWorkspace = 4;
        m_headlineEn = QString("Root storage headroom tight · %1 GiB free on %2")
                           .arg(m_rootFreeGiB, 0, 'f', 1)
                           .arg(m_rootFsType);
        m_headlineZh = QString("根分区余量偏紧 · %2 仅剩 %1 GiB 可用")
                           .arg(m_rootFreeGiB, 0, 'f', 1)
                           .arg(m_rootFsType);
        m_detailEn = "Open Reclaim [5] for risk-graded cache & snapshot-aware cleanup.";
        m_detailZh = "建议按 [5] 进入「清源」执行 Btrfs 快照感知的分级安全回收。";
    } else if (m_cpuTempC >= 84.0) {
        m_suggestedWorkspace = 3;
        m_headlineEn = QString("Silicon thermal elevation (%1°C) · Load %2 / %3%4")
                           .arg(m_cpuTempC, 0, 'f', 0)
                           .arg(m_load1, 0, 'f', 2)
                           .arg(logicalCores())
                           .arg(m_fanRpm > 0 ? QString(" · Fan %1 RPM").arg(m_fanRpm) : QString());
        m_headlineZh = QString("核心封装温度偏高 (%1°C) · 负载 %2 / %3%4")
                           .arg(m_cpuTempC, 0, 'f', 0)
                           .arg(m_load1, 0, 'f', 2)
                           .arg(logicalCores())
                           .arg(m_fanRpm > 0 ? QString(" · 风扇 %1 RPM").arg(m_fanRpm) : QString());
        m_detailEn = "PSI stalls remain near 0% (responsive), but package temperature is elevated; inspect [4] Silicon or [2] top CPU coalitions.";
        m_detailZh = "当前 PSI 压力停顿接近 0%（交互仍流畅），主要由瞬时算力触发高热；可按 [4] 查看温区风扇或按 [2] 检查高算力聚簇。";
    } else {
        m_suggestedWorkspace = 2;
        m_headlineEn = QString("Compute queueing (%1% CPU PSI) · Load %2 / %3 · %4°C")
                           .arg(m_psiCpuSome10, 0, 'f', 1)
                           .arg(m_load1, 0, 'f', 2)
                           .arg(logicalCores())
                           .arg(m_cpuTempC, 0, 'f', 0);
        m_headlineZh = QString("算力排队关注 (CPU PSI %1%) · 负载 %2 / %3 · %4°C")
                           .arg(m_psiCpuSome10, 0, 'f', 1)
                           .arg(m_load1, 0, 'f', 2)
                           .arg(logicalCores())
                           .arg(m_cpuTempC, 0, 'f', 0);
        m_detailEn = "Runqueue saturation detected; inspect active coalitions in [2] or capture On-CPU flame graph in [3].";
        m_detailZh = "检测到运行队列饱和；可按 [2] 查看算力聚簇或按 [3] 抓取 On-CPU 火焰图。";
    }

    writeSharedBarJson();
    emit updated();
}

void SysProbe::writeSharedBarJson() {
    const QString xdg = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (xdg.isEmpty())
        return;
    const QString dirPath = xdg + "/keel";
    QDir().mkpath(dirPath);

    QSaveFile out(dirPath + "/bar.json");
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly))
        return;

    QJsonObject obj;
    obj["tsMs"] = QDateTime::currentMSecsSinceEpoch();
    obj["level"] = m_level;
    obj["summary"] = m_headlineEn;
    obj["summaryEn"] = m_headlineEn;
    obj["summaryZh"] = m_headlineZh;
    obj["cpuLine"] = QString("%1% · PSI %2%").arg(m_cpuBusyPct, 0, 'f', 0).arg(m_psiCpuSome10, 0, 'f', 1);
    obj["memLine"] = QString("%1 / %2 GiB").arg(m_memAvailGiB, 0, 'f', 1).arg(m_memTotalGiB, 0, 'f', 1);
    obj["diskLine"] = QString("%1 GiB free").arg(m_rootFreeGiB, 0, 'f', 1);
    obj["memUsedFrac"] = m_memTotalGiB > 0.1 ? std::clamp((m_memTotalGiB - m_memAvailGiB) / m_memTotalGiB, 0.0, 1.0) : 0.0;
    obj["diskUsedFrac"] = m_rootTotalGiB > 0.1 ? std::clamp(m_rootUsedGiB / m_rootTotalGiB, 0.0, 1.0) : 0.0;
    obj["powerLine"] = m_hasBattery
                           ? QString("%1 · %2°C").arg(m_powerBriefEn).arg(m_cpuTempC, 0, 'f', 0)
                           : QString("%1°C").arg(m_cpuTempC, 0, 'f', 0);

    out.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    out.commit();
}
