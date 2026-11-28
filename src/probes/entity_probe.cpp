#include "entity_probe.h"
#include "sys_probe.h"

#include <QDateTime>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QMetaObject>
#include <QRegularExpression>
#include <QSet>
#include <QtConcurrent>
#include <algorithm>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <systemd/sd-journal.h>
#include <unistd.h>

namespace {

ssize_t readBuf(const char *path, char *buf, size_t cap) {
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

QString unescapeUnitImpl(const QString &unit) {
    QString s = unit;
    s.replace("\\x2d", "-");
    s.replace("\\x2f", "/");
    s.replace("\\x40", "@");
    return s;
}

bool isWrapperLauncherName(const QString &lower) {
    return lower == "gtk-launch" || lower == "uwsm-app" || lower == "xdg-open"
           || lower == "sh" || lower == "bash" || lower == "zsh" || lower == "env"
           || lower == "omarchy-launch-webapp" || lower == "flatpak";
}

QString formatTitleToken(QString s) {
    s = s.trimmed();
    if (s.contains('.'))
        s = s.section('.', -1);
    if (!s.isEmpty())
        s[0] = s[0].toUpper();
    return s;
}

QString cleanCoalitionName(const QString &unit, const QString &comm, const QString &appClass) {
    if (unit == "wayland-wm@hyprland.desktop.service" || unit.contains("hyprland.desktop"))
        return QStringLiteral("Hyprland Desktop & Shell");
    if (unit.startsWith("app-")) {
        // e.g. app-Hyprland-chromium-bd7ce561.scope or app-Hyprland-gtk\x2dlaunch-2818e97e.scope
        QString s = unescapeUnitImpl(unit.mid(4));
        const int atIdx = s.indexOf('@');
        if (atIdx > 0)
            s = s.left(atIdx);
        if (s.endsWith(".scope"))
            s.chop(6);
        if (s.endsWith(".service"))
            s.chop(8);
        if (s.startsWith("Hyprland-"))
            s = s.mid(9);
        const int dash = s.lastIndexOf('-');
        if (dash > 0) {
            const QString tail = s.mid(dash + 1);
            bool hexOrDigits = !tail.isEmpty();
            bool hasDigit = false;
            for (QChar ch : tail) {
                if (ch.isDigit()) hasDigit = true;
                if (!ch.isDigit() && !(ch >= 'a' && ch <= 'f') && !(ch >= 'A' && ch <= 'F'))
                    hexOrDigits = false;
            }
            if (hexOrDigits && hasDigit)
                s = s.left(dash);
        }
        if (s.contains('.'))
            s = s.section('.', -1);
        // Penetrate wrapper launchers (e.g. gtk-launch wrapping Papers) using Hyprland class or actual lead comm!
        if (isWrapperLauncherName(s.toLower())) {
            if (!appClass.isEmpty() && !isWrapperLauncherName(appClass.toLower()))
                return formatTitleToken(appClass);
            if (!comm.isEmpty() && !isWrapperLauncherName(comm.toLower()))
                return formatTitleToken(comm);
        }
        if (!s.isEmpty())
            return formatTitleToken(s);
    }
    if (!unit.isEmpty() && unit != "init.scope" && !unit.startsWith("session-") && !unit.startsWith("user@")) {
        QString s = unescapeUnitImpl(unit);
        if (s.endsWith(".service"))
            s.chop(8);
        return s;
    }
    return comm;
}

double readSmapsPssMiB(int pid) {
    char path[64], buf[1024];
    std::snprintf(path, sizeof(path), "/proc/%d/smaps_rollup", pid);
    if (readBuf(path, buf, sizeof(buf)) <= 0)
        return -1.0;
    const char *p = ::strstr(buf, "Pss:");
    if (!p)
        return -1.0;
    unsigned long long kb = 0;
    if (::sscanf(p, "Pss: %llu kB", &kb) == 1)
        return kb / 1024.0;
    return -1.0;
}

void parseListeningInodes(const char *netPath, QHash<quint64, int> &inodeToPort, bool isTcp) {
    FILE *fp = ::fopen(netPath, "re");
    if (!fp)
        return;
    char line[512];
    bool first = true;
    while (::fgets(line, sizeof(line), fp)) {
        if (first) {
            first = false;
            continue;
        }
        unsigned int lport = 0, state = 0;
        unsigned long ino = 0;
        char laddr[128], raddr[128];
        int slot = 0;
        if (::sscanf(line, " %d: %127[^:]:%X %127s %X %*s %*s %*s %*u %*d %lu",
                     &slot, laddr, &lport, raddr, &state, &ino) >= 6) {
            // TCP 0x0A == TCP_LISTEN; UDP 0x07 ==CLOSE/UNCONNECTED bound socket
            if (ino > 0 && ((isTcp && state == 0x0A) || (!isTcp && state == 0x07 && lport > 0)))
                inodeToPort.insert(ino, static_cast<int>(lport));
        }
    }
    ::fclose(fp);
}

struct DbusUnitRow {
    QString name;
    QString description;
    QString loadState;
    QString activeState;
    QString subState;
    bool userScope = false;
};

void fetchSystemdUnits(const QDBusConnection &bus, bool userScope, QVector<DbusUnitRow> &out) {
    if (!bus.isConnected())
        return;
    QDBusMessage call = QDBusMessage::createMethodCall(
        "org.freedesktop.systemd1",
        "/org/freedesktop/systemd1",
        "org.freedesktop.systemd1.Manager",
        "ListUnits");
    QDBusMessage reply = bus.call(call, QDBus::Block, 600);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
        return;

    const auto arg = reply.arguments().at(0).value<QDBusArgument>();
    arg.beginArray();
    while (!arg.atEnd()) {
        DbusUnitRow r;
        r.userScope = userScope;
        QString following, jobType;
        QDBusObjectPath unitPath, jobPath;
        uint jobId = 0;
        arg.beginStructure();
        arg >> r.name >> r.description >> r.loadState >> r.activeState >> r.subState
            >> following >> unitPath >> jobId >> jobType >> jobPath;
        arg.endStructure();
        if (r.name.endsWith(".service") || r.name.endsWith(".timer") || r.name.endsWith(".mount") || r.name.endsWith(".socket")) {
            if (r.loadState != "not-found")
                out.push_back(r);
        }
    }
    arg.endArray();
}

} // namespace

EntityProbe::EntityProbe(const SysProbe *sysProbe, QObject *parent)
    : QObject(parent), m_sysProbe(sysProbe) {
    QVector<QString> tierLabels;
    const int ncpu = m_sysProbe ? m_sysProbe->logicalCores() : 0;
    tierLabels.reserve(ncpu);
    for (int i = 0; i < ncpu; ++i)
        tierLabels.push_back(m_sysProbe->tierLabelForCpu(i));
    commitScanResult(runBackgroundScan(m_prevPidTicks, m_prevRefreshMs, tierLabels));
}

EntityProbe::~EntityProbe() {
    m_shuttingDown.store(true, std::memory_order_relaxed);
    if (m_scanFuture.isRunning())
        m_scanFuture.waitForFinished();
}

QString EntityProbe::unescapeSystemdUnit(const QString &unit) {
    return unescapeUnitImpl(unit);
}

QString EntityProbe::humanizeCoalitionName(const QString &unit, const QString &comm, const QString &appClass) {
    return cleanCoalitionName(unit, comm, appClass);
}

QByteArray EntityProbe::queryHyprlandSocket(const QByteArray &cmd) {
    const QString his = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
    const QString xdg = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (his.isEmpty() || xdg.isEmpty())
        return {};
    QLocalSocket sock;
    sock.connectToServer(xdg + "/hypr/" + his + "/.socket.sock", QIODevice::ReadWrite);
    if (!sock.waitForConnected(120))
        return {};
    sock.write(cmd);
    sock.flush();
    QByteArray resp;
    while (sock.waitForReadyRead(120))
        resp.append(sock.readAll());
    return resp;
}

void EntityProbe::setFilterQuery(const QString &q) {
    if (m_filter == q)
        return;
    m_filter = q;
    applyFilterAndSort();
    emit filterChanged();
    emit updated();
}

void EntityProbe::toggleSort(const QString &column) {
    if (m_sortBy == column) {
        m_sortAsc = !m_sortAsc;
    } else {
        m_sortBy = column;
        m_sortAsc = (column == "name");
    }
    applyFilterAndSort();
    emit sortChanged();
    emit updated();
}

void EntityProbe::refresh() {
    if (m_shuttingDown.load(std::memory_order_relaxed) || m_scanFuture.isRunning())
        return;
    const QHash<int, quint64> prevTicks = m_prevPidTicks;
    const qint64 prevMs = m_prevRefreshMs;
    QVector<QString> tierLabels;
    const int ncpu = m_sysProbe ? m_sysProbe->logicalCores() : 0;
    tierLabels.reserve(ncpu);
    for (int i = 0; i < ncpu; ++i)
        tierLabels.push_back(m_sysProbe->tierLabelForCpu(i));

    m_scanFuture = QtConcurrent::run([this, prevTicks, prevMs, tierLabels]() {
        if (m_shuttingDown.load(std::memory_order_relaxed))
            return;
        ScanResult res = runBackgroundScan(prevTicks, prevMs, tierLabels);
        if (m_shuttingDown.load(std::memory_order_relaxed))
            return;
        QMetaObject::invokeMethod(this, [this, r = std::move(res)]() mutable {
            if (!m_shuttingDown.load(std::memory_order_relaxed))
                commitScanResult(std::move(r));
        }, Qt::QueuedConnection);
    });
}

EntityProbe::ScanResult EntityProbe::runBackgroundScan(
    const QHash<int, quint64> &prevPidTicks,
    qint64 prevRefreshMs,
    const QVector<QString> &cpuTierLabels) {
    ScanResult out;
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const double dtSec = (prevRefreshMs > 0 && nowMs > prevRefreshMs) ? (nowMs - prevRefreshMs) / 1000.0 : 1.0;
    const long clkTck = std::max(1L, ::sysconf(_SC_CLK_TCK));
    const double pageMiB = ::sysconf(_SC_PAGESIZE) / (1024.0 * 1024.0);

    // 1. Hyprland windows map (PID -> window metadata)
    struct WinInfo {
        QString title;
        QString appClass;
        int workspace = 0;
    };
    QHash<int, WinInfo> pidWindows;
    const QByteArray clientsJson = queryHyprlandSocket("j/clients");
    if (!clientsJson.isEmpty()) {
        const QJsonArray arr = QJsonDocument::fromJson(clientsJson).array();
        for (const QJsonValue &v : arr) {
            const QJsonObject o = v.toObject();
            const int wpid = o.value("pid").toInt();
            if (wpid > 0) {
                pidWindows.insert(wpid, {
                    o.value("title").toString(),
                    o.value("class").toString(),
                    o.value("workspace").toObject().value("id").toInt()
                });
            }
        }
    }

    // 2. Listening socket inodes -> port
    QHash<quint64, int> inodePorts;
    parseListeningInodes("/proc/net/tcp", inodePorts, true);
    parseListeningInodes("/proc/net/tcp6", inodePorts, true);
    parseListeningInodes("/proc/net/udp", inodePorts, false);

    // 3. Scan /proc/<pid>
    struct ProcEntry {
        int pid = 0;
        int ppid = 0;
        int threads = 1;
        int lastCpu = 0;
        char state = 'S';
        double cpuPct = 0.0;
        double rssMiB = 0.0;
        double ussMiB = 0.0;
        double pssMiB = 0.0;
        QString comm;
        QString cmdline;
        QString unit;
        QString coreTier;
        QList<int> ports;
        int winCount = 0;
        QString winTitle;
        QString appClass;
        int workspace = 0;
    };

    QVector<ProcEntry> procs;
    QHash<int, quint64> nextTicks;
    const uid_t myUid = ::getuid();

    if (DIR *dp = ::opendir("/proc")) {
        char buf[2048];
        while (dirent *de = ::readdir(dp)) {
            if (de->d_name[0] < '1' || de->d_name[0] > '9')
                continue;
            const int pid = ::atoi(de->d_name);
            if (pid <= 0)
                continue;

            char path[64];
            std::snprintf(path, sizeof(path), "/proc/%d/stat", pid);
            if (readBuf(path, buf, sizeof(buf)) <= 0)
                continue;

            const char *lp = ::strchr(buf, '(');
            const char *rp = ::strrchr(buf, ')');
            if (!lp || !rp || rp <= lp)
                continue;

            ProcEntry e;
            e.pid = pid;
            e.comm = QString::fromUtf8(lp + 1, static_cast<int>(rp - lp - 1));

            unsigned long utime = 0, stime = 0;
            long numThreads = 1, rssPages = 0;
            int ppid = 0, processor = 0;
            char state = 'S';
            const int parsed = ::sscanf(
                rp + 2,
                "%c %d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu %*d %*d %*d %*d %ld %*d %*u %*u %ld "
                "%*u %*u %*u %*u %*u %*u %*u %*u %*u %*u %*u %*u %*u %*d %d",
                &state, &ppid, &utime, &stime, &numThreads, &rssPages, &processor);
            if (parsed < 6)
                continue;

            e.state = state;
            e.ppid = ppid;
            e.threads = static_cast<int>(std::max(1L, numThreads));
            e.lastCpu = processor;
            e.coreTier = (processor >= 0 && processor < cpuTierLabels.size()) ? cpuTierLabels[processor] : QStringLiteral("C");
            e.rssMiB = std::max(0L, rssPages) * pageMiB;

            const quint64 ticks = utime + stime;
            nextTicks.insert(pid, ticks);
            if (prevRefreshMs > 0 && prevPidTicks.contains(pid)) {
                const quint64 prev = prevPidTicks.value(pid);
                if (ticks >= prev)
                    e.cpuPct = ((ticks - prev) / static_cast<double>(clkTck) / dtSec) * 100.0;
            }

            std::snprintf(path, sizeof(path), "/proc/%d/statm", pid);
            if (readBuf(path, buf, sizeof(buf)) > 0) {
                unsigned long res = 0, shr = 0;
                if (::sscanf(buf, "%*u %lu %lu", &res, &shr) == 2)
                    e.ussMiB = (res > shr ? (res - shr) : 0UL) * pageMiB;
            }
            e.pssMiB = e.ussMiB > 0 ? (e.ussMiB + (e.rssMiB - e.ussMiB) * 0.25) : e.rssMiB;

            std::snprintf(path, sizeof(path), "/proc/%d/cgroup", pid);
            if (readBuf(path, buf, sizeof(buf)) > 0) {
                QString cg = QString::fromUtf8(buf).section('\n', 0, 0).trimmed();
                const int sl = cg.lastIndexOf('/');
                e.unit = sl >= 0 ? cg.mid(sl + 1) : cg;
            }

            std::snprintf(path, sizeof(path), "/proc/%d/cmdline", pid);
            ssize_t cn = readBuf(path, buf, sizeof(buf));
            if (cn > 0) {
                for (ssize_t i = 0; i < cn - 1; ++i)
                    if (buf[i] == '\0')
                        buf[i] = ' ';
                e.cmdline = QString::fromUtf8(buf).trimmed();
            } else {
                e.cmdline = e.comm;
            }

            if (pidWindows.contains(pid)) {
                const auto &w = pidWindows[pid];
                e.winCount = 1;
                e.winTitle = w.title;
                e.appClass = w.appClass;
                e.workspace = w.workspace;
            }

            struct stat st {};
            std::snprintf(path, sizeof(path), "/proc/%d", pid);
            if (!inodePorts.isEmpty() && ::stat(path, &st) == 0 && st.st_uid == myUid) {
                char fdDir[64];
                std::snprintf(fdDir, sizeof(fdDir), "/proc/%d/fd", pid);
                if (DIR *fdd = ::opendir(fdDir)) {
                    int scanned = 0;
                    while (dirent *fde = ::readdir(fdd)) {
                        if (fde->d_name[0] == '.' || ++scanned > 96)
                            continue;
                        char lpath[384], ltarget[128];
                        std::snprintf(lpath, sizeof(lpath), "%s/%s", fdDir, fde->d_name);
                        ssize_t ln = ::readlink(lpath, ltarget, sizeof(ltarget) - 1);
                        if (ln > 8 && ::strncmp(ltarget, "socket:[", 8) == 0) {
                            ltarget[ln] = '\0';
                            quint64 ino = ::strtoull(ltarget + 8, nullptr, 10);
                            if (inodePorts.contains(ino)) {
                                const int prt = inodePorts.value(ino);
                                if (!e.ports.contains(prt))
                                    e.ports.push_back(prt);
                            }
                        }
                    }
                    ::closedir(fdd);
                }
            }

            procs.push_back(e);
        }
        ::closedir(dp);
    }

    out.nextTicks = std::move(nextTicks);
    out.nowMs = nowMs;
    out.totalProcesses = procs.size();

    // Refine exact kernel PSS via smaps_rollup for the top 18 memory processes
    std::sort(procs.begin(), procs.end(), [](const ProcEntry &a, const ProcEntry &b) {
        return (a.cpuPct * 8.0 + a.rssMiB) > (b.cpuPct * 8.0 + b.rssMiB);
    });
    for (int i = 0; i < std::min<int>(18, procs.size()); ++i) {
        double exactPss = readSmapsPssMiB(procs[i].pid);
        if (exactPss >= 0.0)
            procs[i].pssMiB = exactPss;
    }

    struct CoalitionAgg {
        QString id;
        QString title;
        QString unit;
        QString leadComm;
        QString leadAppClass;
        int leadPid = 0;
        double leadScore = -1.0;
        int procCount = 0;
        int threadCount = 0;
        int winCount = 0;
        QSet<int> workspaces;
        QSet<int> ports;
        double cpuPct = 0.0;
        double pssMiB = 0.0;
        bool hasFrozen = false;
        bool hasDiskSleep = false;
    };
    QHash<QString, CoalitionAgg> coalMap;

    QVariantList procList;
    procList.reserve(std::min<int>(180, procs.size()));

    for (int i = 0; i < procs.size(); ++i) {
        const auto &p = procs[i];
        const QString key = (!p.unit.isEmpty() && p.unit != "init.scope" && !p.unit.startsWith("session-"))
                                ? p.unit
                                : p.comm;
        auto &c = coalMap[key];
        if (c.id.isEmpty()) {
            c.id = key;
            c.unit = p.unit;
        }
        const double score = p.winCount * 10000.0 + p.cpuPct * 10.0 + p.pssMiB;
        if (score > c.leadScore) {
            c.leadScore = score;
            c.leadPid = p.pid;
            c.leadComm = p.comm;
            if (!p.appClass.isEmpty())
                c.leadAppClass = p.appClass;
        } else if (c.leadAppClass.isEmpty() && !p.appClass.isEmpty()) {
            c.leadAppClass = p.appClass;
        }
        c.procCount += 1;
        c.threadCount += p.threads;
        c.winCount += p.winCount;
        if (p.workspace > 0)
            c.workspaces.insert(p.workspace);
        for (int prt : p.ports)
            c.ports.insert(prt);
        c.cpuPct += p.cpuPct;
        c.pssMiB += p.pssMiB;
        if (p.state == 'T')
            c.hasFrozen = true;
        if (p.state == 'D')
            c.hasDiskSleep = true;

        if (procList.size() < 160) {
            QStringList portStrs;
            for (int prt : p.ports)
                portStrs.push_back(":" + QString::number(prt));
            QVariantMap pm;
            pm["pid"] = p.pid;
            pm["ppid"] = p.ppid;
            pm["comm"] = p.comm;
            pm["cmdline"] = p.cmdline;
            pm["unit"] = p.unit;
            pm["unitDisplay"] = unescapeUnitImpl(p.unit);
            pm["state"] = QString(QChar(p.state));
            pm["threads"] = p.threads;
            pm["coreTier"] = p.coreTier;
            pm["cpuPct"] = p.cpuPct;
            pm["pssMiB"] = p.pssMiB;
            pm["rssMiB"] = p.rssMiB;
            pm["portsText"] = portStrs.join(" ");
            pm["windowTitle"] = p.winTitle;
            pm["workspace"] = p.workspace;
            procList.push_back(pm);
        }
    }

    QVector<CoalitionAgg> coalVec = coalMap.values().toVector();
    for (auto &c : coalVec)
        c.title = cleanCoalitionName(c.unit, c.leadComm, c.leadAppClass);
    std::sort(coalVec.begin(), coalVec.end(), [](const CoalitionAgg &a, const CoalitionAgg &b) {
        return (a.cpuPct * 12.0 + a.pssMiB + a.winCount * 40.0) > (b.cpuPct * 12.0 + b.pssMiB + b.winCount * 40.0);
    });

    QVariantList coalList;
    coalList.reserve(coalVec.size());
    for (const auto &c : coalVec) {
        QList<int> sortedPorts = c.ports.values();
        std::sort(sortedPorts.begin(), sortedPorts.end());
        QStringList pStrs;
        for (int prt : sortedPorts)
            pStrs.push_back(":" + QString::number(prt));
        const QString pText = pStrs.join(" ");

        if (!c.unit.isEmpty())
            out.unitStats.insert(c.unit, {c.pssMiB, c.cpuPct, pText});

        if (c.pssMiB < 0.5 && c.cpuPct < 0.05 && c.winCount == 0 && c.ports.isEmpty())
            continue;

        QList<int> sortedWs = c.workspaces.values();
        std::sort(sortedWs.begin(), sortedWs.end());
        QStringList wsStrs;
        for (int w : sortedWs)
            wsStrs.push_back("WS " + QString::number(w));

        QVariantMap cm;
        cm["id"] = c.id;
        cm["title"] = c.title;
        cm["unit"] = c.unit;
        cm["unitDisplay"] = unescapeUnitImpl(c.unit);
        cm["leadPid"] = c.leadPid;
        cm["procCount"] = c.procCount;
        cm["threadCount"] = c.threadCount;
        cm["winCount"] = c.winCount;
        cm["workspacesText"] = wsStrs.join(", ");
        cm["portsText"] = pText;
        cm["cpuPct"] = c.cpuPct;
        cm["pssMiB"] = c.pssMiB;
        cm["score"] = c.cpuPct * 12.0 + c.pssMiB + c.winCount * 40.0;
        cm["frozen"] = c.hasFrozen;
        cm["diskSleep"] = c.hasDiskSleep;
        coalList.push_back(cm);
    }

    out.coalitions = std::move(coalList);
    out.processes = std::move(procList);
    return out;
}

void EntityProbe::commitScanResult(ScanResult &&res) {
    m_prevPidTicks = std::move(res.nextTicks);
    m_prevRefreshMs = res.nowMs;
    m_totalProcesses = res.totalProcesses;

    // 4. Systemd user & system units via D-Bus on GUI thread (thread-safe!)
    QVector<DbusUnitRow> unitRows;
    fetchSystemdUnits(QDBusConnection::sessionBus(), true, unitRows);
    fetchSystemdUnits(QDBusConnection::systemBus(), false, unitRows);

    int failedCount = 0;
    for (const auto &u : unitRows)
        if (u.activeState == "failed")
            ++failedCount;
    m_failedUnits = failedCount;

    std::sort(unitRows.begin(), unitRows.end(), [](const DbusUnitRow &a, const DbusUnitRow &b) {
        auto rank = [](const DbusUnitRow &r) {
            if (r.activeState == "failed") return 0;
            if (r.userScope && r.activeState == "active") return 1;
            if (r.activeState == "activating" || r.activeState == "reloading") return 2;
            if (r.activeState == "active") return 3;
            return 4;
        };
        const int ra = rank(a), rb = rank(b);
        return ra != rb ? ra < rb : a.name < b.name;
    });

    QVariantList svcList;
    svcList.reserve(std::min<int>(200, unitRows.size()));
    for (const auto &u : unitRows) {
        if (svcList.size() >= 200)
            break;
        const auto stIt = res.unitStats.constFind(u.name);
        QVariantMap sm;
        sm["name"] = u.name;
        sm["description"] = u.description;
        sm["activeState"] = u.activeState;
        sm["subState"] = u.subState;
        sm["userScope"] = u.userScope;
        sm["scopeLabel"] = u.userScope ? "user" : "system";
        sm["pssMiB"] = stIt != res.unitStats.constEnd() ? stIt->pssMiB : 0.0;
        sm["cpuPct"] = stIt != res.unitStats.constEnd() ? stIt->cpuPct : 0.0;
        sm["portsText"] = stIt != res.unitStats.constEnd() ? stIt->portsText : QString();
        svcList.push_back(sm);
    }

    m_allCoalitions = std::move(res.coalitions);
    m_allProcesses = std::move(res.processes);
    m_allServices = std::move(svcList);
    applyFilterAndSort();
    emit updated();
}

void EntityProbe::applyFilterAndSort() {
    const QString q = m_filter.trimmed().toLower();
    if (q.isEmpty()) {
        m_filteredCoalitions = m_allCoalitions;
        m_filteredProcesses = m_allProcesses;
        m_filteredServices = m_allServices;
    } else {
        auto filterList = [&](const QVariantList &src, std::initializer_list<const char *> keys) {
            QVariantList out;
            for (const QVariant &v : src) {
                const QVariantMap m = v.toMap();
                for (const char *k : keys) {
                    if (m.value(k).toString().toLower().contains(q)) {
                        out.push_back(m);
                        break;
                    }
                }
            }
            return out;
        };
        m_filteredCoalitions = filterList(m_allCoalitions, {"title", "unit", "unitDisplay", "portsText", "workspacesText", "leadPid"});
        m_filteredProcesses = filterList(m_allProcesses, {"comm", "cmdline", "unit", "unitDisplay", "portsText", "windowTitle", "pid"});
        m_filteredServices = filterList(m_allServices, {"name", "description", "activeState", "subState", "portsText"});
    }

    if (m_sortBy == "score")
        return;

    auto sortList = [&](QVariantList &list, const char *nameKey) {
        std::stable_sort(list.begin(), list.end(), [&](const QVariant &va, const QVariant &vb) {
            const QVariantMap a = va.toMap();
            const QVariantMap b = vb.toMap();
            if (m_sortBy == "name") {
                const QString sa = a.value(nameKey).toString().toLower();
                const QString sb = b.value(nameKey).toString().toLower();
                return m_sortAsc ? (sa < sb) : (sa > sb);
            }
            const char *numKey = (m_sortBy == "cpu") ? "cpuPct" : "pssMiB";
            const double da = a.value(numKey).toDouble();
            const double db = b.value(numKey).toDouble();
            return m_sortAsc ? (da < db) : (da > db);
        });
    };
    sortList(m_filteredCoalitions, "title");
    sortList(m_filteredProcesses, "comm");
    sortList(m_filteredServices, "name");
}

QVariantList EntityProbe::whoOwns(const QString &rawQuery) const {
    const QString q = rawQuery.trimmed();
    if (q.isEmpty())
        return {};

    QVariantList results;
    for (const QVariant &v : m_allProcesses) {
        const QVariantMap m = v.toMap();
        if (m.value("portsText").toString().contains(q, Qt::CaseInsensitive)
            || QString::number(m.value("pid").toInt()) == q
            || m.value("comm").toString().contains(q, Qt::CaseInsensitive)
            || m.value("cmdline").toString().contains(q, Qt::CaseInsensitive)
            || m.value("unit").toString().contains(q, Qt::CaseInsensitive)
            || m.value("windowTitle").toString().contains(q, Qt::CaseInsensitive)) {
            results.push_back(m);
            if (results.size() >= 12)
                break;
        }
    }

    // Path FD / cwd lookup when query starts with '/'
    if (q.startsWith('/') && results.isEmpty()) {
        const QByteArray prefix = q.toLocal8Bit();
        if (DIR *dp = ::opendir("/proc")) {
            while (dirent *de = ::readdir(dp)) {
                if (de->d_name[0] < '1' || de->d_name[0] > '9')
                    continue;
                int pid = ::atoi(de->d_name);
                char fdDir[64];
                std::snprintf(fdDir, sizeof(fdDir), "/proc/%d/fd", pid);
                bool hit = false;
                QString matchedTarget;
                if (DIR *fdd = ::opendir(fdDir)) {
                    while (dirent *fde = ::readdir(fdd)) {
                        if (fde->d_name[0] == '.')
                            continue;
                        char lp[384], tgt[512];
                        std::snprintf(lp, sizeof(lp), "%s/%s", fdDir, fde->d_name);
                        ssize_t ln = ::readlink(lp, tgt, sizeof(tgt) - 1);
                        if (ln > 0) {
                            tgt[ln] = '\0';
                            if (::strncmp(tgt, prefix.constData(), static_cast<size_t>(prefix.size())) == 0) {
                                hit = true;
                                matchedTarget = QString::fromUtf8(tgt);
                                break;
                            }
                        }
                    }
                    ::closedir(fdd);
                }
                if (hit) {
                    QVariantMap item;
                    item["pid"] = pid;
                    item["comm"] = QFileInfo(matchedTarget).fileName();
                    item["cmdline"] = matchedTarget;
                    item["unit"] = QStringLiteral("open-fd");
                    results.push_back(item);
                }
            }
            ::closedir(dp);
        }
    }
    return results;
}

void EntityProbe::loadUnitLogs(const QString &unitName, bool userScope) {
    m_selectedLogs.clear();
    if (unitName.isEmpty()) {
        emit logsUpdated();
        return;
    }

    sd_journal *j = nullptr;
    if (sd_journal_open(&j, SD_JOURNAL_LOCAL_ONLY) < 0 || !j) {
        emit logsUpdated();
        return;
    }

    static const QRegularExpression ansiRe(QStringLiteral("\x1b\\[[0-9;?]*[ -/]*[@-~]|\x1b\\][^\x07\x1b]*(?:\x07|\x1b\\\\)"));
    const QByteArray match = (userScope ? QByteArray("_SYSTEMD_USER_UNIT=") : QByteArray("_SYSTEMD_UNIT="))
                             + unitName.toUtf8();
    sd_journal_add_match(j, match.constData(), 0);
    if (sd_journal_seek_tail(j) >= 0) {
        sd_journal_previous_skip(j, 60);
        QString prevMsg;
        int repeatCount = 1;
        while (sd_journal_next(j) > 0) {
            const void *data = nullptr;
            size_t len = 0;
            uint64_t usec = 0;
            sd_journal_get_realtime_usec(j, &usec);
            QString msg;
            if (sd_journal_get_data(j, "MESSAGE", &data, &len) >= 0 && len > 8)
                msg = QString::fromUtf8(static_cast<const char *>(data) + 8, static_cast<int>(len - 8));
            msg.remove(ansiRe);
            for (int ci = 0; ci < msg.size(); ++ci) {
                if (msg[ci].unicode() < 0x20 && msg[ci] != QLatin1Char('\t'))
                    msg[ci] = QLatin1Char(' ');
            }
            msg = msg.simplified();
            if (!msg.isEmpty()) {
                if (msg == prevMsg && !m_selectedLogs.isEmpty()) {
                    ++repeatCount;
                    QVariantMap last = m_selectedLogs.last().toMap();
                    last["message"] = QString("%1  (×%2)").arg(msg).arg(repeatCount);
                    m_selectedLogs.last() = last;
                } else {
                    prevMsg = msg;
                    repeatCount = 1;
                    QVariantMap row;
                    row["time"] = QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(usec / 1000)).toString("HH:mm:ss");
                    row["message"] = msg;
                    m_selectedLogs.push_back(row);
                }
            }
        }
    }
    sd_journal_close(j);
    emit logsUpdated();
}

bool EntityProbe::focusHyprlandWindow(int pid) {
    if (pid <= 0)
        return false;
    const QByteArray resp = queryHyprlandSocket(QByteArray("dispatch focuswindow pid:") + QByteArray::number(pid));
    m_lastActionMsg = QString("Focused window for PID %1").arg(pid);
    emit actionFeedback();
    return resp.contains("ok");
}

bool EntityProbe::sendProcessSignal(int pid, const QString &action) {
    if (pid <= 1 || pid == ::getpid())
        return false;
    int sig = SIGTERM;
    if (action == "kill") sig = SIGKILL;
    else if (action == "freeze") sig = SIGSTOP;
    else if (action == "resume") sig = SIGCONT;

    const int rc = ::kill(pid, sig);
    if (rc == 0) {
        m_lastActionMsg = QString("Sent %1 to PID %2").arg(action.toUpper()).arg(pid);
        refresh();
    } else {
        m_lastActionMsg = QString("Permission denied or process gone (PID %1)").arg(pid);
    }
    emit actionFeedback();
    return rc == 0;
}

bool EntityProbe::controlUserService(const QString &unitName, const QString &action) {
    if (unitName.isEmpty())
        return false;
    QString method = "RestartUnit";
    if (action == "stop") method = "StopUnit";
    else if (action == "start") method = "StartUnit";

    QDBusMessage call = QDBusMessage::createMethodCall(
        "org.freedesktop.systemd1",
        "/org/freedesktop/systemd1",
        "org.freedesktop.systemd1.Manager",
        method);
    call << unitName << QStringLiteral("replace");
    QDBusMessage reply = QDBusConnection::sessionBus().call(call, QDBus::Block, 1500);
    const bool ok = (reply.type() == QDBusMessage::ReplyMessage);
    m_lastActionMsg = ok ? QString("%1 succeeded on %2").arg(method, unitName)
                         : QString("%1 failed: %2").arg(method, reply.errorMessage());
    refresh();
    emit actionFeedback();
    return ok;
}

void EntityProbe::pickActiveWindow() {
    // Queries Hyprland's active or second-most-recent client window so clicking from Keel locates the neighbor app
    const QByteArray clientsJson = queryHyprlandSocket("j/clients");
    const QJsonArray arr = QJsonDocument::fromJson(clientsJson).array();
    const int selfPid = ::getpid();
    int bestPid = 0;
    int bestFocusHistory = 999999;
    QString bestTitle;
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        const int p = o.value("pid").toInt();
        const int fh = o.value("focusHistoryID").toInt(999999);
        if (p > 0 && p != selfPid && fh < bestFocusHistory) {
            bestFocusHistory = fh;
            bestPid = p;
            bestTitle = o.value("class").toString();
        }
    }
    if (bestPid > 0) {
        setFilterQuery(QString::number(bestPid));
        m_lastActionMsg = QString("Located recent desktop window: %1 (PID %2)").arg(bestTitle).arg(bestPid);
    } else {
        m_lastActionMsg = QStringLiteral("No external Hyprland window found.");
    }
    emit actionFeedback();
}
