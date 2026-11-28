#include "fast_cli.h"

#include <arpa/inet.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifndef KEEL_VERSION
#define KEEL_VERSION "0.1.1"
#endif

namespace {

struct Ansi {
    bool on = false;
    Ansi() {
        on = (::isatty(STDOUT_FILENO) == 1) && (::getenv("NO_COLOR") == nullptr);
    }
    const char *reset() const { return on ? "\x1b[0m" : ""; }
    const char *bold() const { return on ? "\x1b[1m" : ""; }
    const char *dim() const { return on ? "\x1b[2m" : ""; }
    const char *cyan() const { return on ? "\x1b[36m" : ""; }
    const char *green() const { return on ? "\x1b[32m" : ""; }
    const char *yellow() const { return on ? "\x1b[33m" : ""; }
    const char *red() const { return on ? "\x1b[31m" : ""; }
};

ssize_t readSmallFile(const char *path, char *buf, size_t cap) {
    int fd = ::open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return -1;
    ssize_t n = ::pread(fd, buf, cap - 1, 0);
    ::close(fd);
    if (n < 0)
        return -1;
    buf[n] = '\0';
    return n;
}

std::string jsonEscape(const std::string &s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c >= 0x20)
                out.push_back(static_cast<char>(c));
            break;
        }
    }
    return out;
}

double parsePsiAvg10(const char *path, const char *kind) {
    char buf[512];
    if (readSmallFile(path, buf, sizeof(buf)) <= 0)
        return 0.0;
    const char *line = ::strstr(buf, kind);
    if (!line)
        return 0.0;
    const char *avg = ::strstr(line, "avg10=");
    if (!avg)
        return 0.0;
    return ::strtod(avg + 6, nullptr);
}

struct QuickStatus {
    double load1 = 0.0, load5 = 0.0;
    long ncpus = 1;
    double psiCpu10 = 0.0, psiMemSome10 = 0.0, psiMemFull10 = 0.0, psiIoSome10 = 0.0, psiIoFull10 = 0.0;
    double memTotalGiB = 0.0, memAvailGiB = 0.0, pageCacheGiB = 0.0, swapUsedGiB = 0.0;
    double rootFreeGiB = 0.0, rootTotalGiB = 0.0, rootUsedPct = 0.0;
    bool hasBattery = false, acOnline = true;
    int batPct = 100;
    double powerW = 0.0;
    std::string batStatus;
    double maxTempC = 0.0;
    std::string level = "nominal";
    std::string summaryEn;
    std::string summaryZh;
};

QuickStatus collectQuickStatus() {
    QuickStatus s;
    s.ncpus = ::sysconf(_SC_NPROCESSORS_ONLN);
    if (s.ncpus < 1)
        s.ncpus = 1;

    char buf[4096];
    if (readSmallFile("/proc/loadavg", buf, sizeof(buf)) > 0) {
        ::sscanf(buf, "%lf %lf", &s.load1, &s.load5);
    }

    s.psiCpu10 = parsePsiAvg10("/proc/pressure/cpu", "some");
    s.psiMemSome10 = parsePsiAvg10("/proc/pressure/memory", "some");
    s.psiMemFull10 = parsePsiAvg10("/proc/pressure/memory", "full");
    s.psiIoSome10 = parsePsiAvg10("/proc/pressure/io", "some");
    s.psiIoFull10 = parsePsiAvg10("/proc/pressure/io", "full");

    if (readSmallFile("/proc/meminfo", buf, sizeof(buf)) > 0) {
        unsigned long long memTotal = 0, memAvail = 0, cached = 0, sreclaim = 0, swapTotal = 0, swapFree = 0;
        char *save = nullptr;
        for (char *line = ::strtok_r(buf, "\n", &save); line; line = ::strtok_r(nullptr, "\n", &save)) {
            unsigned long long val = 0;
            if (::sscanf(line, "MemTotal: %llu kB", &val) == 1) memTotal = val;
            else if (::sscanf(line, "MemAvailable: %llu kB", &val) == 1) memAvail = val;
            else if (::sscanf(line, "Cached: %llu kB", &val) == 1) cached = val;
            else if (::sscanf(line, "SReclaimable: %llu kB", &val) == 1) sreclaim = val;
            else if (::sscanf(line, "SwapTotal: %llu kB", &val) == 1) swapTotal = val;
            else if (::sscanf(line, "SwapFree: %llu kB", &val) == 1) swapFree = val;
        }
        constexpr double kToGiB = 1.0 / (1024.0 * 1024.0);
        s.memTotalGiB = memTotal * kToGiB;
        s.memAvailGiB = memAvail * kToGiB;
        s.pageCacheGiB = (cached + sreclaim) * kToGiB;
        s.swapUsedGiB = (swapTotal > swapFree ? (swapTotal - swapFree) : 0ULL) * kToGiB;
    }

    struct statvfs vfs {};
    if (::statvfs("/", &vfs) == 0 && vfs.f_blocks > 0) {
        const double totalB = static_cast<double>(vfs.f_blocks) * vfs.f_frsize;
        const double availB = static_cast<double>(vfs.f_bavail) * vfs.f_frsize;
        constexpr double kBToGiB = 1.0 / (1024.0 * 1024.0 * 1024.0);
        s.rootTotalGiB = totalB * kBToGiB;
        s.rootFreeGiB = availB * kBToGiB;
        s.rootUsedPct = totalB > 0 ? ((totalB - availB) / totalB) * 100.0 : 0.0;
    }

    if (DIR *ps = ::opendir("/sys/class/power_supply")) {
        while (dirent *de = ::readdir(ps)) {
            if (de->d_name[0] == '.')
                continue;
            std::string base = std::string("/sys/class/power_supply/") + de->d_name;
            char tbuf[64];
            if (readSmallFile((base + "/type").c_str(), tbuf, sizeof(tbuf)) <= 0)
                continue;
            if (::strncmp(tbuf, "Mains", 5) == 0 || ::strncmp(tbuf, "USB", 3) == 0) {
                char obuf[32];
                if (readSmallFile((base + "/online").c_str(), obuf, sizeof(obuf)) > 0)
                    s.acOnline = (::atoi(obuf) == 1);
            } else if (::strncmp(tbuf, "Battery", 7) == 0) {
                s.hasBattery = true;
                char cbuf[64];
                if (readSmallFile((base + "/capacity").c_str(), cbuf, sizeof(cbuf)) > 0)
                    s.batPct = ::atoi(cbuf);
                if (readSmallFile((base + "/power_now").c_str(), cbuf, sizeof(cbuf)) > 0)
                    s.powerW = ::atoll(cbuf) / 1e6;
                if (readSmallFile((base + "/status").c_str(), cbuf, sizeof(cbuf)) > 0) {
                    s.batStatus = cbuf;
                    while (!s.batStatus.empty() && (s.batStatus.back() == '\n' || s.batStatus.back() == '\r' || s.batStatus.back() == ' '))
                        s.batStatus.pop_back();
                }
            }
        }
        ::closedir(ps);
    }

    if (DIR *hm = ::opendir("/sys/class/hwmon")) {
        while (dirent *de = ::readdir(hm)) {
            if (de->d_name[0] == '.')
                continue;
            std::string tpath = std::string("/sys/class/hwmon/") + de->d_name + "/temp1_input";
            char tbuf[64];
            if (readSmallFile(tpath.c_str(), tbuf, sizeof(tbuf)) > 0) {
                double tc = ::atoll(tbuf) / 1000.0;
                if (tc > s.maxTempC && tc < 130.0)
                    s.maxTempC = tc;
            }
        }
        ::closedir(hm);
    }

    // Avoid false-alarming single-shot CLI on transient 95C Intel Turbo spikes; reserve action for true pressure or >=100C
    if (s.psiMemFull10 >= 10.0 || s.memAvailGiB < 1.5 || s.rootFreeGiB < 8.0 || s.maxTempC >= 100.0) {
        s.level = "action";
    } else if (s.psiCpu10 >= 15.0 || s.psiIoFull10 >= 8.0 || s.psiMemSome10 >= 5.0
               || s.memAvailGiB < 3.5 || s.rootFreeGiB < 20.0 || s.maxTempC >= 88.0) {
        s.level = "watch";
    } else {
        s.level = "nominal";
    }

    char en[256], zh[256];
    if (s.level == "nominal") {
        std::snprintf(en, sizeof(en), "%.1f GiB available · load %.2f/%ld · %.0f°C",
                      s.memAvailGiB, s.load1, s.ncpus, s.maxTempC);
        std::snprintf(zh, sizeof(zh), "可用内存 %.1f GiB · 负载 %.2f/%ld · %.0f°C",
                      s.memAvailGiB, s.load1, s.ncpus, s.maxTempC);
    } else if (s.psiMemFull10 >= 5.0 || s.memAvailGiB < 3.5) {
        std::snprintf(en, sizeof(en), "Memory pressure %.1f%% · %.1f GiB left", s.psiMemFull10, s.memAvailGiB);
        std::snprintf(zh, sizeof(zh), "内存压力停顿 %.1f%% · 剩余 %.1f GiB", s.psiMemFull10, s.memAvailGiB);
    } else if (s.psiIoFull10 >= 8.0) {
        std::snprintf(en, sizeof(en), "Disk I/O stall %.1f%% · load %.2f", s.psiIoFull10, s.load1);
        std::snprintf(zh, sizeof(zh), "磁盘 I/O 停顿 %.1f%% · 负载 %.2f", s.psiIoFull10, s.load1);
    } else if (s.rootFreeGiB < 20.0) {
        std::snprintf(en, sizeof(en), "Root storage tight: %.1f GiB free", s.rootFreeGiB);
        std::snprintf(zh, sizeof(zh), "根分区余量偏紧：剩余 %.1f GiB", s.rootFreeGiB);
    } else {
        std::snprintf(en, sizeof(en), "Elevated load %.2f/%ld · CPU PSI %.1f%% · %.0f°C",
                      s.load1, s.ncpus, s.psiCpu10, s.maxTempC);
        std::snprintf(zh, sizeof(zh), "负载偏高 %.2f/%ld · CPU 停顿 %.1f%% · %.0f°C",
                      s.load1, s.ncpus, s.psiCpu10, s.maxTempC);
    }
    s.summaryEn = en;
    s.summaryZh = zh;
    return s;
}

int runStatusCli(bool asJson, bool asBarJson) {
    const QuickStatus s = collectQuickStatus();
    const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::system_clock::now().time_since_epoch())
                           .count();
    if (asBarJson || asJson) {
        char cpuLine[96], memLine[96], diskLine[96], powerLine[96];
        std::snprintf(cpuLine, sizeof(cpuLine), "%.2f / %ld · PSI %.1f%%", s.load1, s.ncpus, s.psiCpu10);
        std::snprintf(memLine, sizeof(memLine), "%.1f / %.1f GiB", s.memAvailGiB, s.memTotalGiB);
        std::snprintf(diskLine, sizeof(diskLine), "%.1f GiB free (%.0f%%)", s.rootFreeGiB, s.rootUsedPct);
        if (s.hasBattery) {
            if (s.batStatus == "Discharging" && s.powerW >= 0.5)
                std::snprintf(powerLine, sizeof(powerLine), "BAT %d%% · -%.1f W · %.0f°C", s.batPct, s.powerW, s.maxTempC);
            else if (s.batStatus == "Charging" && s.powerW >= 1.0)
                std::snprintf(powerLine, sizeof(powerLine), "AC %d%% · +%.1f W · %.0f°C", s.batPct, s.powerW, s.maxTempC);
            else if (s.acOnline)
                std::snprintf(powerLine, sizeof(powerLine), "AC %d%% · Full · %.0f°C", s.batPct, s.maxTempC);
            else
                std::snprintf(powerLine, sizeof(powerLine), "BAT %d%% · %.0f°C", s.batPct, s.maxTempC);
        } else {
            std::snprintf(powerLine, sizeof(powerLine), "AC · %.0f°C", s.maxTempC);
        }
        const double memUsedFrac = s.memTotalGiB > 0.1 ? std::clamp((s.memTotalGiB - s.memAvailGiB) / s.memTotalGiB, 0.0, 1.0) : 0.0;
        const double diskUsedFrac = std::clamp(s.rootUsedPct / 100.0, 0.0, 1.0);
        std::printf(
            "{\"tsMs\":%lld,\"level\":\"%s\",\"summary\":\"%s\",\"summaryEn\":\"%s\",\"summaryZh\":\"%s\","
            "\"cpuLine\":\"%s\",\"memLine\":\"%s\",\"diskLine\":\"%s\",\"powerLine\":\"%s\","
            "\"memUsedFrac\":%.3f,\"diskUsedFrac\":%.3f,"
            "\"load1\":%.2f,\"ncpus\":%ld,\"psiCpu10\":%.2f,\"psiMemFull10\":%.2f,\"psiIoFull10\":%.2f,"
            "\"memAvailGiB\":%.2f,\"memTotalGiB\":%.2f,\"pageCacheGiB\":%.2f,\"rootFreeGiB\":%.2f,\"maxTempC\":%.1f}\n",
            static_cast<long long>(nowMs),
            s.level.c_str(),
            jsonEscape(s.summaryEn).c_str(),
            jsonEscape(s.summaryEn).c_str(),
            jsonEscape(s.summaryZh).c_str(),
            jsonEscape(cpuLine).c_str(),
            jsonEscape(memLine).c_str(),
            jsonEscape(diskLine).c_str(),
            jsonEscape(powerLine).c_str(),
            memUsedFrac, diskUsedFrac,
            s.load1, s.ncpus, s.psiCpu10, s.psiMemFull10, s.psiIoFull10,
            s.memAvailGiB, s.memTotalGiB, s.pageCacheGiB, s.rootFreeGiB, s.maxTempC);
        return 0;
    }

    const Ansi c;
    const char *lvlCol = (s.level == "action") ? c.red() : (s.level == "watch" ? c.yellow() : c.green());
    std::printf("%sKeel · 龙骨%s  %s● %s%s\n", c.bold(), c.reset(), lvlCol, s.level.c_str(), c.reset());
    std::printf("  %sSummary%s  %s\n", c.dim(), c.reset(), s.summaryEn.c_str());
    std::printf("  %s摘要%s     %s\n", c.dim(), c.reset(), s.summaryZh.c_str());
    std::printf("  %sCPU/PSI%s  load %.2f / %ld threads · cpu=%.1f%% mem=%.1f%% io=%.1f%%\n",
                c.dim(), c.reset(), s.load1, s.ncpus, s.psiCpu10, s.psiMemFull10, s.psiIoFull10);
    std::printf("  %sMemory%s   %.1f / %.1f GiB avail %s(%.1f GiB page cache, %.1f GiB swap)%s\n",
                c.dim(), c.reset(), s.memAvailGiB, s.memTotalGiB, c.dim(), s.pageCacheGiB, s.swapUsedGiB, c.reset());
    std::printf("  %sStorage%s  %.1f GiB free / %.1f GiB root %s(%.1f%% used)%s\n",
                c.dim(), c.reset(), s.rootFreeGiB, s.rootTotalGiB, c.dim(), s.rootUsedPct, c.reset());
    return 0;
}

std::string readProcCmdline(int pid) {
    char path[64], buf[1024];
    std::snprintf(path, sizeof(path), "/proc/%d/cmdline", pid);
    ssize_t n = readSmallFile(path, buf, sizeof(buf));
    if (n <= 0) {
        std::snprintf(path, sizeof(path), "/proc/%d/comm", pid);
        if (readSmallFile(path, buf, sizeof(buf)) <= 0)
            return {};
        std::string s(buf);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r'))
            s.pop_back();
        return s;
    }
    for (ssize_t i = 0; i < n - 1; ++i)
        if (buf[i] == '\0')
            buf[i] = ' ';
    return std::string(buf);
}

std::string readProcUnit(int pid) {
    char path[64], buf[1024];
    std::snprintf(path, sizeof(path), "/proc/%d/cgroup", pid);
    if (readSmallFile(path, buf, sizeof(buf)) <= 0)
        return {};
    std::string s(buf);
    auto nl = s.find('\n');
    if (nl != std::string::npos)
        s.resize(nl);
    auto slash = s.rfind('/');
    return slash != std::string::npos ? s.substr(slash + 1) : s;
}

void collectPortInodes(const char *netFile, int targetPort, std::unordered_set<unsigned long> &inodes) {
    FILE *fp = ::fopen(netFile, "re");
    if (!fp)
        return;
    char line[512];
    bool header = true;
    while (::fgets(line, sizeof(line), fp)) {
        if (header) {
            header = false;
            continue;
        }
        unsigned int localPort = 0, state = 0;
        unsigned long inode = 0;
        char localAddr[128], remAddr[128];
        int idx = 0;
        if (::sscanf(line, " %d: %127[^:]:%X %127s %X %*s %*s %*s %*u %*d %lu",
                     &idx, localAddr, &localPort, remAddr, &state, &inode) >= 6) {
            if (static_cast<int>(localPort) == targetPort && inode > 0)
                inodes.insert(inode);
        }
    }
    ::fclose(fp);
}

int runWhoCli(const std::string &query, bool asJson) {
    struct Match {
        int pid = 0;
        std::string reason;
        std::string unit;
        std::string cmdline;
    };
    std::vector<Match> matches;

    int port = -1;
    if (!query.empty() && query[0] == ':')
        port = ::atoi(query.c_str() + 1);
    else {
        bool allDigits = !query.empty();
        for (char c : query)
            if (c < '0' || c > '9')
                allDigits = false;
        if (allDigits) {
            int val = ::atoi(query.c_str());
            char procPath[64];
            std::snprintf(procPath, sizeof(procPath), "/proc/%d/stat", val);
            if (::access(procPath, R_OK) == 0) {
                matches.push_back({val, "pid", readProcUnit(val), readProcCmdline(val)});
            }
            if (val > 0 && val <= 65535)
                port = val;
        }
    }

    std::unordered_set<unsigned long> targetInodes;
    if (port > 0) {
        collectPortInodes("/proc/net/tcp", port, targetInodes);
        collectPortInodes("/proc/net/tcp6", port, targetInodes);
        collectPortInodes("/proc/net/udp", port, targetInodes);
        collectPortInodes("/proc/net/udp6", port, targetInodes);
    }

    const bool isPath = !query.empty() && query[0] == '/';
    if (DIR *proc = ::opendir("/proc")) {
        while (dirent *de = ::readdir(proc)) {
            if (de->d_name[0] < '1' || de->d_name[0] > '9')
                continue;
            const int pid = ::atoi(de->d_name);
            if (pid <= 0 || pid == ::getpid())
                continue;

            bool matched = false;
            std::string reason;

            if (!targetInodes.empty() || isPath) {
                char fdDirPath[64];
                std::snprintf(fdDirPath, sizeof(fdDirPath), "/proc/%d/fd", pid);
                if (DIR *fdd = ::opendir(fdDirPath)) {
                    while (dirent *fde = ::readdir(fdd)) {
                        if (fde->d_name[0] == '.')
                            continue;
                        char linkPath[384], target[512];
                        std::snprintf(linkPath, sizeof(linkPath), "%s/%s", fdDirPath, fde->d_name);
                        ssize_t ln = ::readlink(linkPath, target, sizeof(target) - 1);
                        if (ln <= 0)
                            continue;
                        target[ln] = '\0';
                        if (!targetInodes.empty() && ::strncmp(target, "socket:[", 8) == 0) {
                            unsigned long ino = ::strtoul(target + 8, nullptr, 10);
                            if (targetInodes.count(ino)) {
                                matched = true;
                                reason = "port :" + std::to_string(port);
                                break;
                            }
                        }
                        if (isPath && ::strncmp(target, query.c_str(), query.size()) == 0) {
                            matched = true;
                            reason = std::string("open fd -> ") + target;
                            break;
                        }
                    }
                    ::closedir(fdd);
                }
                if (!matched && isPath) {
                    char cwdPath[64], target[512];
                    std::snprintf(cwdPath, sizeof(cwdPath), "/proc/%d/cwd", pid);
                    ssize_t ln = ::readlink(cwdPath, target, sizeof(target) - 1);
                    if (ln > 0) {
                        target[ln] = '\0';
                        if (::strncmp(target, query.c_str(), query.size()) == 0) {
                            matched = true;
                            reason = std::string("cwd -> ") + target;
                        }
                    }
                }
            }

            const std::string cmd = readProcCmdline(pid);
            const std::string unit = readProcUnit(pid);
            if (!matched && port < 0 && !isPath && !query.empty()) {
                if (cmd.find(query) != std::string::npos || unit.find(query) != std::string::npos) {
                    matched = true;
                    reason = "name/unit match";
                }
            }

            if (matched)
                matches.push_back({pid, reason, unit, cmd});
        }
        ::closedir(proc);
    }

    if (asJson) {
        std::printf("{\"query\":\"%s\",\"count\":%zu,\"matches\":[",
                    jsonEscape(query).c_str(), matches.size());
        for (size_t i = 0; i < matches.size(); ++i) {
            const auto &m = matches[i];
            std::printf("%s{\"pid\":%d,\"reason\":\"%s\",\"unit\":\"%s\",\"cmdline\":\"%s\"}",
                        i ? "," : "", m.pid, jsonEscape(m.reason).c_str(),
                        jsonEscape(m.unit).c_str(), jsonEscape(m.cmdline).c_str());
        }
        std::printf("]}\n");
        return 0;
    }

    const Ansi c;
    if (matches.empty()) {
        std::printf("%sNo live entity owns '%s'.%s\n", c.dim(), query.c_str(), c.reset());
        return 0;
    }
    std::printf("%s%-7s  %-18s  %-30s  %s%s\n", c.dim(), "PID", "REASON", "UNIT", "COMMAND", c.reset());
    for (const auto &m : matches) {
        std::printf("%s%-7d%s  %s%-18s%s  %s%-30s%s  %s\n",
                    c.bold(), m.pid, c.reset(),
                    c.cyan(), m.reason.c_str(), c.reset(),
                    c.dim(), m.unit.c_str(), c.reset(),
                    m.cmdline.c_str());
    }
    return 0;
}

void printHelp() {
    std::printf(
        "Keel (龙骨) %s — Zero-tax system steward & telemetry workbench for Omarchy\n\n"
        "Usage:\n"
        "  keel [--page 1..6] [--find <query>]     Open interactive workbench\n"
        "  keel status [--json | --bar-json]       Instant OS posture snapshot\n"
        "  keel who <:port | /path | pid | name>   Locate owning process & systemd unit [--json]\n"
        "  keel top [--limit N] [--json]           Snapshot top memory/CPU processes & units\n"
        "  keel silicon [--json]                   Audit battery wear, NVMe PCIe links, fans & USB speed\n"
        "  keel reclaim [--dry-run] [--json]       Non-destructive Btrfs-aware cache & storage audit\n"
        "  keel skill [install | remove | --print] Manage bundled ~/.agents/skills/keel/SKILL.md\n"
        "  keel --version | --help                 Print version or help\n",
        KEEL_VERSION);
}

std::string trimLine(const char *path) {
    char buf[256];
    if (readSmallFile(path, buf, sizeof(buf)) <= 0)
        return {};
    std::string s(buf);
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t'))
        s.pop_back();
    return s;
}

int runTopCli(int limit, bool asJson) {
    if (limit <= 0)
        limit = 12;
    struct Row {
        int pid = 0;
        double rssMiB = 0.0;
        double ussMiB = 0.0;
        unsigned long long cpuSec = 0;
        std::string comm;
        std::string unit;
    };
    std::vector<Row> rows;
    const double pageMiB = ::sysconf(_SC_PAGESIZE) / (1024.0 * 1024.0);
    const long clk = std::max(1L, ::sysconf(_SC_CLK_TCK));

    if (DIR *dp = ::opendir("/proc")) {
        char buf[1024];
        while (dirent *de = ::readdir(dp)) {
            if (de->d_name[0] < '1' || de->d_name[0] > '9')
                continue;
            const int pid = ::atoi(de->d_name);
            char p[64];
            std::snprintf(p, sizeof(p), "/proc/%d/stat", pid);
            if (readSmallFile(p, buf, sizeof(buf)) <= 0)
                continue;
            const char *lp = ::strchr(buf, '(');
            const char *rp = ::strrchr(buf, ')');
            if (!lp || !rp || rp <= lp)
                continue;
            const std::string commStr(lp + 1, static_cast<size_t>(rp - lp - 1));
            unsigned long ut = 0, st = 0;
            long rssPages = 0;
            if (::sscanf(rp + 2, "%*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu %*d %*d %*d %*d %*d %*d %*u %*u %ld",
                         &ut, &st, &rssPages) < 3)
                continue;

            double uss = 0.0;
            std::snprintf(p, sizeof(p), "/proc/%d/statm", pid);
            if (readSmallFile(p, buf, sizeof(buf)) > 0) {
                unsigned long res = 0, shr = 0;
                if (::sscanf(buf, "%*u %lu %lu", &res, &shr) == 2)
                    uss = (res > shr ? (res - shr) : 0UL) * pageMiB;
            }
            rows.push_back({
                pid,
                std::max(0L, rssPages) * pageMiB,
                uss,
                (ut + st) / static_cast<unsigned long long>(clk),
                commStr,
                readProcUnit(pid)
            });
        }
        ::closedir(dp);
    }

    std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
        return (a.ussMiB + a.cpuSec * 0.5) > (b.ussMiB + b.cpuSec * 0.5);
    });
    if (static_cast<int>(rows.size()) > limit)
        rows.resize(static_cast<size_t>(limit));

    if (asJson) {
        std::printf("{\"count\":%zu,\"processes\":[", rows.size());
        for (size_t i = 0; i < rows.size(); ++i) {
            const auto &r = rows[i];
            std::printf("%s{\"pid\":%d,\"comm\":\"%s\",\"unit\":\"%s\",\"ussMiB\":%.1f,\"rssMiB\":%.1f,\"cpuSec\":%llu}",
                        i ? "," : "", r.pid, jsonEscape(r.comm).c_str(), jsonEscape(r.unit).c_str(),
                        r.ussMiB, r.rssMiB, r.cpuSec);
        }
        std::printf("]}\n");
        return 0;
    }

    const Ansi c;
    std::printf("%s%-7s  %10s  %10s  %8s  %-22s  %s%s\n",
                c.dim(), "PID", "USS(MiB)", "RSS(MiB)", "CPU(s)", "COMM", "UNIT", c.reset());
    for (const auto &r : rows) {
        std::printf("%s%-7d%s  %s%10.1f%s  %10.1f  %8llu  %-22s  %s%s%s\n",
                    c.dim(), r.pid, c.reset(),
                    c.bold(), r.ussMiB, c.reset(),
                    r.rssMiB, r.cpuSec, r.comm.c_str(),
                    c.dim(), r.unit.c_str(), c.reset());
    }
    return 0;
}

int runSiliconCli(bool asJson) {
    bool batPresent = false;
    int batPct = 100, batCycles = 0;
    double wearPct = 0.0, batWatts = 0.0;
    std::string batStatus;
    std::string profile = trimLine("/sys/firmware/acpi/platform_profile");
    if (profile.empty()) {
        const std::string epp = trimLine("/sys/devices/system/cpu/cpu0/cpufreq/energy_performance_preference");
        if (epp == "performance")
            profile = "performance";
        else if (epp == "power" || epp == "balance_power")
            profile = "power-saver";
        else if (!epp.empty())
            profile = "balanced";
    }
    if (profile.empty())
        profile = "unknown";

    if (DIR *ps = ::opendir("/sys/class/power_supply")) {
        while (dirent *de = ::readdir(ps)) {
            if (de->d_name[0] == '.')
                continue;
            std::string b = std::string("/sys/class/power_supply/") + de->d_name;
            if (trimLine((b + "/type").c_str()) == "Battery") {
                batPresent = true;
                batStatus = trimLine((b + "/status").c_str());
                batPct = ::atoi(trimLine((b + "/capacity").c_str()).c_str());
                batCycles = ::atoi(trimLine((b + "/cycle_count").c_str()).c_str());
                double full = ::atoll(trimLine((b + "/energy_full").c_str()).c_str()) / 1e6;
                double design = ::atoll(trimLine((b + "/energy_full_design").c_str()).c_str()) / 1e6;
                batWatts = ::atoll(trimLine((b + "/power_now").c_str()).c_str()) / 1e6;
                if (design > 1.0 && full > 0.1)
                    wearPct = std::max(0.0, (1.0 - full / design) * 100.0);
            }
        }
        ::closedir(ps);
    }

    struct NvmeInfo {
        std::string name, model, link;
        int curW = 0, maxW = 0;
        double tempC = 0.0;
        bool degraded = false;
    };
    std::vector<NvmeInfo> nvmes;
    if (DIR *nd = ::opendir("/sys/class/nvme")) {
        while (dirent *de = ::readdir(nd)) {
            if (de->d_name[0] == '.')
                continue;
            std::string b = std::string("/sys/class/nvme/") + de->d_name;
            NvmeInfo info;
            info.name = de->d_name;
            info.model = trimLine((b + "/model").c_str());
            std::string cs = trimLine((b + "/device/current_link_speed").c_str());
            std::string ms = trimLine((b + "/device/max_link_speed").c_str());
            auto stripPcie = [](std::string &v) {
                auto pos = v.find(" PCIe");
                if (pos != std::string::npos)
                    v.erase(pos, 5);
            };
            stripPcie(cs);
            stripPcie(ms);
            info.curW = ::atoi(trimLine((b + "/device/current_link_width").c_str()).c_str());
            info.maxW = ::atoi(trimLine((b + "/device/max_link_width").c_str()).c_str());
            info.degraded = (info.maxW > 0 && info.curW > 0 && info.curW < info.maxW);
            info.link = cs.empty() ? "integrated" : ("PCIe " + cs + " x" + std::to_string(info.curW) + " (max " + ms + " x" + std::to_string(info.maxW) + ")");
            if (DIR *hd = ::opendir(b.c_str())) {
                while (dirent *hde = ::readdir(hd)) {
                    if (::strncmp(hde->d_name, "hwmon", 5) == 0) {
                        info.tempC = ::atoll(trimLine((b + "/" + hde->d_name + "/temp1_input").c_str()).c_str()) / 1000.0;
                        break;
                    }
                }
                ::closedir(hd);
            }
            nvmes.push_back(info);
        }
        ::closedir(nd);
    }

    std::vector<std::string> usbWarnings;
    if (DIR *ud = ::opendir("/sys/bus/usb/devices")) {
        while (dirent *de = ::readdir(ud)) {
            if (de->d_name[0] == '.' || ::strchr(de->d_name, ':') || ::strncmp(de->d_name, "usb", 3) == 0)
                continue;
            std::string b = std::string("/sys/bus/usb/devices/") + de->d_name;
            int speed = ::atoi(trimLine((b + "/speed").c_str()).c_str());
            std::string ver = trimLine((b + "/version").c_str());
            std::string prod = trimLine((b + "/product").c_str());
            if (speed == 480 && !ver.empty() && ver[0] == '3' && !prod.empty())
                usbWarnings.push_back(prod + " Negotiated 480Mbps on USB 3.x descriptor");
        }
        ::closedir(ud);
    }

    if (asJson) {
        std::printf("{\"powerProfile\":\"%s\",\"battery\":{\"present\":%s,\"pct\":%d,\"wearPct\":%.1f,\"cycles\":%d,\"watts\":%.2f},\"nvme\":[",
                    jsonEscape(profile).c_str(), batPresent ? "true" : "false", batPct, wearPct, batCycles, batWatts);
        for (size_t i = 0; i < nvmes.size(); ++i) {
            const auto &n = nvmes[i];
            std::printf("%s{\"name\":\"%s\",\"model\":\"%s\",\"link\":\"%s\",\"tempC\":%.1f,\"degraded\":%s}",
                        i ? "," : "", jsonEscape(n.name).c_str(), jsonEscape(n.model).c_str(),
                        jsonEscape(n.link).c_str(), n.tempC, n.degraded ? "true" : "false");
        }
        std::printf("],\"usbWarnings\":[");
        for (size_t i = 0; i < usbWarnings.size(); ++i)
            std::printf("%s\"%s\"", i ? "," : "", jsonEscape(usbWarnings[i]).c_str());
        std::printf("]}\n");
        return 0;
    }

    const Ansi c;
    std::printf("%sKeel Silicon & Bus Audit%s  %s(profile: %s)%s\n", c.bold(), c.reset(), c.cyan(), profile.c_str(), c.reset());
    if (batPresent) {
        const bool activeFlow = (batStatus == "Charging" || batStatus == "Discharging") && batWatts >= 0.5;
        if (activeFlow) {
            std::printf("  %sBattery%s  %d%% · wear %.1f%% · %d cycles · %s%.1f W (%s)\n",
                        c.dim(), c.reset(), batPct, wearPct, batCycles,
                        batStatus == "Charging" ? "+" : "-",
                        batWatts, batStatus.c_str());
        } else {
            std::printf("  %sBattery%s  %d%% · wear %.1f%% · %d cycles · %s\n",
                        c.dim(), c.reset(), batPct, wearPct, batCycles,
                        batStatus.empty() ? "AC Full" : batStatus.c_str());
        }
    }
    for (const auto &n : nvmes)
        std::printf("  %sNVMe%s     %-6s %-32s  %s%s%s  %s%.0f°C%s%s\n",
                    c.dim(), c.reset(), n.name.c_str(), n.model.c_str(),
                    c.dim(), n.link.c_str(), c.reset(),
                    n.tempC >= 65.0 ? c.yellow() : c.green(), n.tempC, c.reset(),
                    n.degraded ? " [LINK DEGRADED]" : "");
    for (const auto &w : usbWarnings)
        std::printf("  %sUSB Warn%s %s\n", c.yellow(), c.reset(), w.c_str());
    return 0;
}

long long quickDirBytes(const std::string &root, int capFiles, int depth = 0) {
    if (depth > 6 || capFiles <= 0)
        return 0;
    DIR *dp = ::opendir(root.c_str());
    if (!dp)
        return 0;
    long long sum = 0;
    int seen = 0;
    while (dirent *de = ::readdir(dp)) {
        if (de->d_name[0] == '.' && (de->d_name[1] == '\0' || (de->d_name[1] == '.' && de->d_name[2] == '\0')))
            continue;
        if (++seen > capFiles)
            break;
        std::string child = root + "/" + de->d_name;
        struct stat st {};
        if (::lstat(child.c_str(), &st) != 0)
            continue;
        if (S_ISREG(st.st_mode))
            sum += static_cast<long long>(st.st_blocks) * 512LL;
        else if (S_ISDIR(st.st_mode) && !S_ISLNK(st.st_mode))
            sum += quickDirBytes(child, capFiles / 4 + 64, depth + 1);
    }
    ::closedir(dp);
    return sum;
}

int runReclaimCli(bool asJson) {
    const char *homeEnv = ::getenv("HOME");
    const std::string home = homeEnv ? homeEnv : "/tmp";

    bool isBtrfs = false;
    char mbuf[8192];
    if (readSmallFile("/proc/mounts", mbuf, sizeof(mbuf)) > 0) {
        if (::strstr(mbuf, " / btrfs "))
            isBtrfs = true;
    }

    struct Item {
        const char *id;
        int tier;
        std::string path;
        long long bytes;
        const char *cmd;
    };
    std::vector<Item> items;
    auto probe = [&](const char *id, int tier, const std::string &p, const char *cmd, long long minB) {
        long long b = quickDirBytes(p, 4000);
        if (b >= minB)
            items.push_back({id, tier, p, b, cmd});
    };

    probe("pacman-cache", 1, "/var/cache/pacman/pkg", "pkexec paccache -rk2 && pkexec paccache -ruk0", 64LL * 1024 * 1024);
    probe("systemd-journal", 1, "/var/log/journal", "pkexec journalctl --vacuum-time=14d", 200LL * 1024 * 1024);
    probe("systemd-coredumps", 1, "/var/lib/systemd/coredump", "pkexec systemd-tmpfiles --clean", 1024 * 1024);
    probe("xdg-trash", 1, home + "/.local/share/Trash/files", "rm -rf ~/.local/share/Trash/{files,info}/*", 1024 * 1024);
    probe("uv-cache", 2, home + "/.cache/uv", "uv cache clean", 16LL * 1024 * 1024);
    probe("cargo-cache", 2, home + "/.cargo/registry/cache", "rm -rf ~/.cargo/registry/cache/*", 16LL * 1024 * 1024);
    probe("pip-cache", 2, home + "/.cache/pip", "rm -rf ~/.cache/pip/*", 16LL * 1024 * 1024);
    probe("go-build", 2, home + "/.cache/go-build", "go clean -cache", 16LL * 1024 * 1024);

    if (asJson) {
        std::printf("{\"dryRun\":true,\"rootBtrfs\":%s,\"shaderCachesProtected\":true,\"items\":[",
                    isBtrfs ? "true" : "false");
        for (size_t i = 0; i < items.size(); ++i) {
            const auto &it = items[i];
            std::printf("%s{\"id\":\"%s\",\"tier\":%d,\"path\":\"%s\",\"bytes\":%lld,\"miB\":%.1f,\"command\":\"%s\"}",
                        i ? "," : "", it.id, it.tier, jsonEscape(it.path).c_str(),
                        it.bytes, it.bytes / (1024.0 * 1024.0), jsonEscape(it.cmd).c_str());
        }
        std::printf("]}\n");
        return 0;
    }

    const Ansi c;
    std::printf("%sKeel Reclaim Dry-Run%s  %s(root=%s · Mesa/Qt shader caches protected)%s\n",
                c.bold(), c.reset(), c.dim(), isBtrfs ? "btrfs" : "posix", c.reset());
    for (const auto &it : items) {
        const char *tc = (it.tier == 1) ? c.green() : c.cyan();
        std::printf("  %s[Tier %d]%s %-20s %s%8.1f MiB%s   %s$ %s%s\n",
                    tc, it.tier, c.reset(), it.id,
                    c.bold(), it.bytes / (1024.0 * 1024.0), c.reset(),
                    c.dim(), it.cmd, c.reset());
    }
    return 0;
}

const char *bundledAgentSkillMarkdown() {
    return R"SKILL(---
name: keel
description: >
  Inspect live Linux/Omarchy system posture, pressure stalls (PSI), memory anatomy,
  process/port/mount ownership, battery/NVMe/USB hardware health, and Btrfs-safe
  reclaimable caches via the fast headless `keel` CLI (<5ms, JSON output, zero GUI).
  Use whenever diagnosing slowness, locating who owns a port or mount, checking
  hardware/thermal/cable health, or auditing disk space on this machine.
---

# Keel (`keel`) — Agent System Steward CLI

`keel` runs without a display and emits structured JSON for fast, read-only diagnosis:

```bash
keel status --json              # Overall Nominal/Watch/Action, load, PSI stalls, RAM/page-cache, root free GiB, temp
keel who :5432 --json           # Locate PID, cgroup/systemd unit, and cmdline owning a TCP/UDP port
keel who /mnt/external --json   # Locate open FDs or working directories blocking unmount
keel top --limit 15 --json      # Top processes ranked by exclusive USS memory + CPU time with systemd units
keel silicon --json             # Battery wear/cycles/watts, NVMe PCIe link width degradation, USB 480Mbps cable warnings
keel reclaim --dry-run --json   # Non-destructive Btrfs-aware audit of safe & rebuildable caches (protects GPU/Qt shaders)
```

## Rules
- All commands above are 100% read-only and unprivileged.
- Never run `echo 3 > /proc/sys/vm/drop_caches` or wipe `~/.cache/mesa_shader_cache*` / `qtshadercache*`.
- On Omarchy, always update via `omarchy update` (creates Limine Btrfs snapshot), never bare `pacman -Syu`.
)SKILL";
}

void mkdirParents(const std::string &dir) {
    std::string acc;
    for (size_t i = 0; i < dir.size(); ++i) {
        acc.push_back(dir[i]);
        if (dir[i] == '/' && acc.size() > 1)
            ::mkdir(acc.c_str(), 0755);
    }
    ::mkdir(dir.c_str(), 0755);
}

int runSkillCli(const std::string &action, bool printOnly) {
    if (printOnly || action == "print") {
        std::fputs(bundledAgentSkillMarkdown(), stdout);
        return 0;
    }
    const char *homeEnv = ::getenv("HOME");
    if (!homeEnv || !*homeEnv) {
        std::fprintf(stderr, "HOME is not set.\n");
        return 1;
    }
    const std::string skillDir = std::string(homeEnv) + "/.agents/skills/keel";
    const std::string skillFile = skillDir + "/SKILL.md";

    if (action == "remove" || action == "uninstall") {
        ::unlink(skillFile.c_str());
        ::rmdir(skillDir.c_str());
        std::printf("Removed %s\n", skillFile.c_str());
        return 0;
    }

    if (action.empty() || action == "install") {
        mkdirParents(skillDir);
        const std::string tmpFile = skillFile + ".tmp." + std::to_string(::getpid());
        int fd = ::open(tmpFile.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
        if (fd < 0) {
            std::fprintf(stderr, "Failed to create %s\n", tmpFile.c_str());
            return 1;
        }
        const char *content = bundledAgentSkillMarkdown();
        const size_t len = ::strlen(content);
        const ssize_t wr = ::write(fd, content, len);
        ::fsync(fd);
        ::close(fd);
        if (wr != static_cast<ssize_t>(len) || ::rename(tmpFile.c_str(), skillFile.c_str()) != 0) {
            ::unlink(tmpFile.c_str());
            std::fprintf(stderr, "Failed to install %s\n", skillFile.c_str());
            return 1;
        }
        std::printf("Installed agent skill: %s\n", skillFile.c_str());
        return 0;
    }

    std::fprintf(stderr, "Usage: keel skill [install | remove | --print]\n");
    return 2;
}

} // namespace

int tryRunFastCli(int argc, char *argv[], GuiLaunchOptions &guiOpts) {
    bool asJson = false;
    bool asBarJson = false;
    bool printOnly = false;
    int limit = 12;
    std::string subcmd;
    std::string arg;

    for (int i = 1; i < argc; ++i) {
        const char *a = argv[i];
        if (::strcmp(a, "--help") == 0 || ::strcmp(a, "-h") == 0) {
            printHelp();
            return 0;
        }
        if (::strcmp(a, "--version") == 0 || ::strcmp(a, "-v") == 0) {
            std::printf("keel %s\n", KEEL_VERSION);
            return 0;
        }
        if (::strcmp(a, "--json") == 0) {
            asJson = true;
            continue;
        }
        if (::strcmp(a, "--bar-json") == 0) {
            asBarJson = true;
            continue;
        }
        if (::strcmp(a, "--dry-run") == 0) {
            continue;
        }
        if (::strcmp(a, "--print") == 0) {
            printOnly = true;
            continue;
        }
        if (::strcmp(a, "--limit") == 0 && i + 1 < argc) {
            limit = ::atoi(argv[++i]);
            continue;
        }
        if (::strcmp(a, "--page") == 0 && i + 1 < argc) {
            int p = ::atoi(argv[++i]);
            if (p >= 1 && p <= 6)
                guiOpts.initialPage = p - 1;
            continue;
        }
        if (::strcmp(a, "--find") == 0 && i + 1 < argc) {
            std::snprintf(guiOpts.initialQuery, sizeof(guiOpts.initialQuery), "%s", argv[++i]);
            continue;
        }
        if (subcmd.empty() && a[0] != '-') {
            subcmd = a;
        } else if (arg.empty() && a[0] != '-') {
            arg = a;
        }
    }

    if (subcmd == "open" || subcmd.empty())
        return -1;
    if (subcmd == "status")
        return runStatusCli(asJson, asBarJson);
    if (subcmd == "who") {
        if (arg.empty()) {
            std::fprintf(stderr, "Usage: keel who <:port | /path | pid | name> [--json]\n");
            return 2;
        }
        return runWhoCli(arg, asJson);
    }
    if (subcmd == "top")
        return runTopCli(limit, asJson);
    if (subcmd == "silicon")
        return runSiliconCli(asJson);
    if (subcmd == "reclaim")
        return runReclaimCli(asJson);
    if (subcmd == "skill")
        return runSkillCli(arg, printOnly);

    std::fprintf(stderr, "Unknown command '%s'. Run 'keel --help'.\n", subcmd.c_str());
    return 2;
}
