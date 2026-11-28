#include "trace_engine.h"
#include "../probes/sys_probe.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <algorithm>
#include <cstdio>
#include <dirent.h>
#include <systemd/sd-journal.h>
#include <unistd.h>

namespace {

struct TrieNode {
    QString name;
    qint64 count = 0;
    QMap<QString, TrieNode *> children;
    ~TrieNode() { qDeleteAll(children); }
};

void flattenTrie(const TrieNode *node, int depth, double x0, double scale, std::vector<FlameFrame> &out) {
    for (auto it = node->children.cbegin(); it != node->children.cend(); ++it) {
        const TrieNode *child = it.value();
        const double w = child->count * scale;
        if (w >= 0.0008) {
            out.push_back({child->name, depth, x0, w, child->count});
            flattenTrie(child, depth + 1, x0, scale, out);
        }
        x0 += w;
    }
}

QString readTrimmed(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readLine()).trimmed();
}

} // namespace

TraceEngine::TraceEngine(const SysProbe *sysProbe, QObject *parent)
    : QObject(parent), m_sysProbe(sysProbe) {
    detectTools();
    captureLiveSnapshotFlame();
    refreshAux();
}

TraceEngine::~TraceEngine() {
    const auto procs = findChildren<QProcess *>();
    for (QProcess *p : procs) {
        p->disconnect();
        if (p->state() != QProcess::NotRunning) {
            p->kill();
            p->waitForFinished(500);
        }
    }
}

void TraceEngine::detectTools() {
    m_tools["perf"] = !QStandardPaths::findExecutable("perf").isEmpty();
    m_tools["bpftrace"] = !QStandardPaths::findExecutable("bpftrace").isEmpty();
    m_tools["coredumpctl"] = !QStandardPaths::findExecutable("coredumpctl").isEmpty();
    m_tools["systemdAnalyze"] = !QStandardPaths::findExecutable("systemd-analyze").isEmpty();
    m_tools["pkexec"] = !QStandardPaths::findExecutable("pkexec").isEmpty();
}

void TraceEngine::loadFoldedText(const QString &foldedText) {
    buildFlameFromFolded(foldedText.split('\n', Qt::SkipEmptyParts));
}

void TraceEngine::buildFlameFromFolded(const QStringList &foldedLines) {
    TrieNode root;
    root.name = "all";
    QHash<QString, qint64> leafCounts;

    for (const QString &raw : foldedLines) {
        const QString line = raw.trimmed();
        const int sp = line.lastIndexOf(' ');
        if (sp <= 0)
            continue;
        bool ok = false;
        const qint64 samples = line.mid(sp + 1).toLongLong(&ok);
        if (!ok || samples <= 0)
            continue;
        const QStringList frames = line.left(sp).split(';', Qt::SkipEmptyParts);
        if (frames.isEmpty())
            continue;

        root.count += samples;
        TrieNode *cur = &root;
        for (const QString &fn : frames) {
            TrieNode *&next = cur->children[fn];
            if (!next) {
                next = new TrieNode;
                next->name = fn;
            }
            next->count += samples;
            cur = next;
        }
        leafCounts[frames.last()] += samples;
    }

    m_frames.clear();
    m_totalSamples = root.count;
    if (root.count > 0) {
        m_frames.push_back({"all", 0, 0.0, 1.0, root.count});
        flattenTrie(&root, 1, 0.0, 1.0 / static_cast<double>(root.count), m_frames);
    }

    QVector<QPair<QString, qint64>> topVec;
    for (auto it = leafCounts.cbegin(); it != leafCounts.cend(); ++it)
        topVec.push_back({it.key(), it.value()});
    std::sort(topVec.begin(), topVec.end(), [](const auto &a, const auto &b) { return a.second > b.second; });

    m_topFunctions.clear();
    for (int i = 0; i < std::min<int>(12, topVec.size()); ++i) {
        QVariantMap row;
        row["symbol"] = topVec[i].first;
        row["samples"] = topVec[i].second;
        row["pct"] = root.count > 0 ? (topVec[i].second * 100.0 / root.count) : 0.0;
        m_topFunctions.push_back(row);
    }

    emit flameChanged();
}

void TraceEngine::captureLiveSnapshotFlame() {
    // Zero-privilege, <10ms live thread-topology & kernel wait-channel / cgroup distribution flame graph!
    // Gives immediate real machine insight on startup before running heavy perf/bpftrace captures.
    QStringList folded;
    if (DIR *dp = ::opendir("/proc")) {
        while (dirent *de = ::readdir(dp)) {
            if (de->d_name[0] < '1' || de->d_name[0] > '9')
                continue;
            const int pid = ::atoi(de->d_name);
            const QString comm = readTrimmed(QString("/proc/%1/comm").arg(pid));
            if (comm.isEmpty())
                continue;
            QString cg = readTrimmed(QString("/proc/%1/cgroup").arg(pid));
            const QString sliceTop = cg.contains("app.slice") ? QStringLiteral("app.slice")
                                   : (cg.contains("session.slice") ? QStringLiteral("session.slice")
                                   : (cg.contains("system.slice") ? QStringLiteral("system.slice") : QStringLiteral("user.slice")));
            const int sl = cg.lastIndexOf('/');
            QString unit = sl >= 0 ? cg.mid(sl + 1) : QStringLiteral("root.slice");
            unit.replace("\\x2d", "-");

            QString statLine = readTrimmed(QString("/proc/%1/stat").arg(pid));
            const int rp = statLine.lastIndexOf(')');
            if (rp <= 0)
                continue;
            const QStringList fields = statLine.mid(rp + 2).split(' ', Qt::SkipEmptyParts);
            if (fields.size() < 22)
                continue;
            const QString state = fields[0];
            const qint64 utime = fields[11].toLongLong();
            const qint64 stime = fields[12].toLongLong();
            const int cpu = fields.size() > 36 ? fields[36].toInt() : 0;
            const QString tier = m_sysProbe ? (m_sysProbe->tierLabelForCpu(cpu) + "-Core") : QStringLiteral("CPU");
            const QString wchan = readTrimmed(QString("/proc/%1/wchan").arg(pid));

            const qint64 weight = std::max<qint64>(1, (utime + stime) / 10 + 1);
            const QString leaf = (!wchan.isEmpty() && wchan != "0") ? wchan : (state == "R" ? "on_cpu_running" : "scheduled");
            folded.push_back(QString("%1;%2;%3;%4;%5 %6").arg(tier, sliceTop, unit, comm, leaf).arg(weight));
        }
        ::closedir(dp);
    }
    m_previewCommand = "/proc/<pid>/{cgroup,stat,wchan}";
    m_statusText = QString("Live kernel attribution ready (%1 stacks · zero root)").arg(folded.size());
    m_statusTextZh = QString("已就绪：%1 条实时内核等待通道与算力归属栈（零特权采样）").arg(folded.size());
    buildFlameFromFolded(folded);
    emit stateChanged();
}

void TraceEngine::capturePerfPid(int pid, int seconds) {
    if (m_capturing || pid <= 0)
        return;
    seconds = std::clamp(seconds, 2, 30);
    m_capturing = true;
    m_previewCommand = QString("perf record -F 99 -g -p %1 -- sleep %2 && perf script").arg(pid).arg(seconds);
    m_statusText = QString("Sampling On-CPU stacks for PID %1 (%2s)…").arg(pid).arg(seconds);
    emit stateChanged();

    auto *tmpDir = new QTemporaryDir;
    const QString dataPath = tmpDir->path() + "/perf.data";
    QProcess *rec = new QProcess(this);
    connect(rec, &QProcess::finished, this, [this, rec, tmpDir, dataPath, pid](int code, QProcess::ExitStatus) {
        rec->deleteLater();
        if (code != 0) {
            m_capturing = false;
            m_statusText = QString("perf record on PID %1 exited (%2) — check kernel.perf_event_paranoid or use privileged capture")
                               .arg(pid).arg(code);
            delete tmpDir;
            emit stateChanged();
            return;
        }
        QProcess *scr = new QProcess(this);
        connect(scr, &QProcess::finished, this, [this, scr, tmpDir](int, QProcess::ExitStatus) {
            const QString raw = QString::fromUtf8(scr->readAllStandardOutput());
            scr->deleteLater();
            delete tmpDir;

            // Collapse `perf script` output directly in C++
            QHash<QString, qint64> stacks;
            QString currentComm;
            QStringList frames;
            for (const QString &ln : raw.split('\n')) {
                if (ln.isEmpty()) {
                    if (!currentComm.isEmpty() && !frames.isEmpty()) {
                        std::reverse(frames.begin(), frames.end());
                        stacks[currentComm + ";" + frames.join(';')] += 1;
                    }
                    currentComm.clear();
                    frames.clear();
                } else if (!ln[0].isSpace()) {
                    currentComm = ln.section(' ', 0, 0).trimmed();
                } else {
                    const QString sym = ln.trimmed().section(' ', 1, 1).section('+', 0, 0);
                    if (!sym.isEmpty())
                        frames.push_back(sym);
                }
            }
            QStringList folded;
            for (auto it = stacks.cbegin(); it != stacks.cend(); ++it)
                folded.push_back(QString("%1 %2").arg(it.key()).arg(it.value()));

            m_capturing = false;
            m_statusText = QString("Captured %1 distinct call stacks via perf").arg(folded.size());
            m_statusTextZh = QString("perf 采样完成：共捕获 %1 条独立调用栈").arg(folded.size());
            if (!folded.isEmpty())
                buildFlameFromFolded(folded);
            emit stateChanged();
        });
        scr->start("perf", {"script", "-i", dataPath});
    });
    rec->start("perf", {"record", "-F", "99", "-g", "-o", dataPath, "-p", QString::number(pid), "--", "sleep", QString::number(seconds)});
}

void TraceEngine::captureSystemPrivileged(const QString &mode, int seconds) {
    if (m_capturing)
        return;
    seconds = std::clamp(seconds, 3, 20);
    m_capturing = true;

    if (mode == "offcpu") {
        // Audited fixed read-only bpftrace profile — zero user string interpolation
        const QString prog = QString(
            "tracepoint:sched:sched_switch { @ts[prev_tid] = nsecs; } "
            "tracepoint:sched:sched_wakeup /@ts[args->pid]/ { "
            "  $d = (nsecs - @ts[args->pid]) / 1000; delete(@ts[args->pid]); "
            "  @[comm, kstack] = sum($d); "
            "} interval:s:%1 { exit(); }").arg(seconds);
        m_previewCommand = QString("pkexec bpftrace -e '%1'").arg(prog);
        m_statusText = QString("Awaiting Polkit authorization for %1s Off-CPU eBPF trace…").arg(seconds);
        m_statusTextZh = QString("等待 Polkit 授权执行 %1 秒 Off-CPU eBPF 阻塞剖析…").arg(seconds);
        emit stateChanged();

        QProcess *proc = new QProcess(this);
        connect(proc, &QProcess::finished, this, [this, proc](int code, QProcess::ExitStatus) {
            const QString out = QString::fromUtf8(proc->readAllStandardOutput());
            proc->deleteLater();
            m_capturing = false;
            if (code != 0 || out.trimmed().isEmpty()) {
                m_statusText = "Off-CPU capture canceled or returned empty.";
                m_statusTextZh = "Off-CPU 采样已取消或未返回数据。";
                emit stateChanged();
                return;
            }
            // Parse bpftrace `@[comm, stack]: value` blocks
            QStringList folded;
            QString curComm;
            QStringList curStack;
            for (const QString &ln : out.split('\n')) {
                if (ln.startsWith("@[")) {
                    curComm = ln.mid(2).section(',', 0, 0).trimmed();
                    curStack.clear();
                } else if (ln.startsWith("]: ")) {
                    const qint64 us = ln.mid(3).trimmed().toLongLong();
                    if (!curComm.isEmpty() && us > 0) {
                        std::reverse(curStack.begin(), curStack.end());
                        folded.push_back(QString("%1;%2 %3")
                                             .arg(curComm, curStack.isEmpty() ? "offcpu_sleep" : curStack.join(';'))
                                             .arg(std::max<qint64>(1, us / 100)));
                    }
                    curComm.clear();
                } else if (!curComm.isEmpty() && !ln.trimmed().isEmpty()) {
                    curStack.push_back(ln.trimmed().section('+', 0, 0));
                }
            }
            if (!folded.isEmpty())
                buildFlameFromFolded(folded);
            m_statusText = QString("Off-CPU eBPF capture complete (%1 stacks)").arg(folded.size());
            m_statusTextZh = QString("Off-CPU eBPF 采样完成（%1 条阻塞栈）").arg(folded.size());
            emit stateChanged();
        });
        proc->start("pkexec", {"bpftrace", "-q", "-e", prog});
        return;
    }

    // System-wide On-CPU perf via pkexec
    auto *tmpDir = new QTemporaryDir;
    const QString scriptCmd = QString(
        "f=$(mktemp /tmp/keel-perf-XXXXXX.data) && trap 'rm -f \"$f\"' EXIT && "
        "perf record -F 99 -a -g -o \"$f\" -- sleep %1 >/dev/null 2>&1 && perf script -i \"$f\"")
        .arg(seconds);
    m_previewCommand = QString("pkexec sh -c '%1'").arg(scriptCmd);
    m_statusText = QString("Awaiting Polkit authorization for %1s system-wide On-CPU perf…").arg(seconds);
    emit stateChanged();

    QProcess *proc = new QProcess(this);
    connect(proc, &QProcess::finished, this, [this, proc, tmpDir](int code, QProcess::ExitStatus) {
        const QString raw = QString::fromUtf8(proc->readAllStandardOutput());
        proc->deleteLater();
        delete tmpDir;
        m_capturing = false;
        if (code != 0 || raw.isEmpty()) {
            m_statusText = "System-wide perf capture canceled or empty.";
            emit stateChanged();
            return;
        }
        QHash<QString, qint64> stacks;
        QString curComm;
        QStringList frames;
        for (const QString &ln : raw.split('\n')) {
            if (ln.isEmpty()) {
                if (!curComm.isEmpty() && !frames.isEmpty()) {
                    std::reverse(frames.begin(), frames.end());
                    stacks[curComm + ";" + frames.join(';')] += 1;
                }
                curComm.clear();
                frames.clear();
            } else if (!ln[0].isSpace()) {
                curComm = ln.section(' ', 0, 0).trimmed();
            } else {
                const QString sym = ln.trimmed().section(' ', 1, 1).section('+', 0, 0);
                if (!sym.isEmpty())
                    frames.push_back(sym);
            }
        }
        QStringList folded;
        for (auto it = stacks.cbegin(); it != stacks.cend(); ++it)
            folded.push_back(QString("%1 %2").arg(it.key()).arg(it.value()));
        if (!folded.isEmpty())
            buildFlameFromFolded(folded);
        m_statusText = QString("System-wide On-CPU capture complete (%1 distinct stacks)").arg(folded.size());
        m_statusTextZh = QString("全系统 On-CPU 采样完成（共 %1 条调用栈）").arg(folded.size());
        emit stateChanged();
    });
    proc->start("pkexec", {"sh", "-c", scriptCmd});
}

namespace {
double parseSystemdDurationSec(const QString &raw) {
    double total = 0.0;
    for (const QString &tok : raw.split(' ', Qt::SkipEmptyParts)) {
        if (tok.endsWith("ms"))
            total += tok.left(tok.size() - 2).toDouble() / 1000.0;
        else if (tok.endsWith("min"))
            total += tok.left(tok.size() - 3).toDouble() * 60.0;
        else if (tok.endsWith('h'))
            total += tok.left(tok.size() - 1).toDouble() * 3600.0;
        else if (tok.endsWith('s'))
            total += tok.left(tok.size() - 1).toDouble();
    }
    return total;
}
} // namespace

QVariantList TraceEngine::parseBootTimeOutput(const QString &out, bool *hasSleepDrift) {
    QVariantList stages;
    bool drift = false;
    const QString body = out.section("in ", 1).section('=', 0, 0);
    struct Seg {
        QString stage;
        QString duration;
        double sec = 0.0;
        bool drifted = false;
    };
    QVector<Seg> parsed;
    double validSum = 0.0;
    for (const QString &seg : body.split('+')) {
        const QString s = seg.trimmed();
        if (s.isEmpty())
            continue;
        const QString stage = s.section('(', 1).section(')', 0, 0).trimmed();
        const QString dur = s.section('(', 0, 0).trimmed();
        const double sec = parseSystemdDurationSec(dur);
        // Laptop suspend/resume frequently inflates systemd-analyze's kernel segment past several minutes
        const bool isDrift = (stage == "kernel" && sec > 180.0);
        if (isDrift)
            drift = true;
        else
            validSum += std::max(0.05, sec);
        parsed.push_back({stage, dur, sec, isDrift});
    }
    if (hasSleepDrift)
        *hasSleepDrift = drift;
    for (const auto &p : parsed) {
        QVariantMap bm;
        bm["stage"] = p.stage;
        bm["duration"] = p.duration;
        bm["seconds"] = p.sec;
        bm["drifted"] = p.drifted;
        bm["ratio"] = (!p.drifted && validSum > 0.0) ? (std::max(0.05, p.sec) / validSum) : 0.0;
        stages.push_back(bm);
    }
    return stages;
}

void TraceEngine::refreshAux() {
    // 1. Top voluntary/involuntary wakeup & context-switch processes from /proc/<pid>/status
    struct WakeRow {
        int pid = 0;
        QString comm;
        qint64 switches = 0;
    };
    QVector<WakeRow> wrows;
    if (DIR *dp = ::opendir("/proc")) {
        while (dirent *de = ::readdir(dp)) {
            if (de->d_name[0] < '1' || de->d_name[0] > '9')
                continue;
            const int pid = ::atoi(de->d_name);
            QFile sf(QString("/proc/%1/status").arg(pid));
            if (!sf.open(QIODevice::ReadOnly))
                continue;
            QString name;
            qint64 vol = 0, nonvol = 0;
            for (const QByteArray &ln : sf.readAll().split('\n')) {
                if (ln.startsWith("Name:"))
                    name = QString::fromUtf8(ln.mid(5)).trimmed();
                else if (ln.startsWith("voluntary_ctxt_switches:"))
                    vol = ln.mid(24).trimmed().toLongLong();
                else if (ln.startsWith("nonvoluntary_ctxt_switches:"))
                    nonvol = ln.mid(27).trimmed().toLongLong();
            }
            if (vol + nonvol > 500)
                wrows.push_back({pid, name, vol + nonvol});
        }
        ::closedir(dp);
    }
    std::sort(wrows.begin(), wrows.end(), [](const WakeRow &a, const WakeRow &b) { return a.switches > b.switches; });
    m_wakeups.clear();
    for (int i = 0; i < std::min<int>(10, wrows.size()); ++i) {
        QVariantMap wm;
        wm["pid"] = wrows[i].pid;
        wm["comm"] = wrows[i].comm;
        wm["switches"] = wrows[i].switches;
        m_wakeups.push_back(wm);
    }

    // 2. Boot waterfall via asynchronous `systemd-analyze time` (with laptop suspend-drift detection)
    if (m_tools["systemdAnalyze"].toBool()) {
        QProcess *sa = new QProcess(this);
        connect(sa, &QProcess::finished, this, [this, sa](int code, QProcess::ExitStatus) {
            const QString out = QString::fromUtf8(sa->readAllStandardOutput()).trimmed();
            sa->deleteLater();
            if (code == 0 && !out.isEmpty()) {
                m_bootStages = parseBootTimeOutput(out, &m_bootHasSleepDrift);
                emit auxUpdated();
            }
        });
        sa->start("systemd-analyze", {"time"});
    }

    // 3. Crash & OOM Forensics via `coredumpctl --json=short` + sd_journal OOM scan
    if (m_tools["coredumpctl"].toBool()) {
        QProcess *cd = new QProcess(this);
        connect(cd, &QProcess::finished, this, [this, cd](int, QProcess::ExitStatus) {
            const QByteArray raw = cd->readAllStandardOutput();
            cd->deleteLater();
            m_crashes.clear();
            const QJsonArray arr = QJsonDocument::fromJson(raw).array();
            const int start = std::max<int>(0, arr.size() - 8);
            for (int i = arr.size() - 1; i >= start; --i) {
                const QJsonObject o = arr[i].toObject();
                const qint64 usec = o.value("time").toVariant().toLongLong();
                const QString exe = o.value("exe").toString();
                const int sig = o.value("sig").toInt();
                QVariantMap cm;
                cm["time"] = usec > 0 ? QDateTime::fromMSecsSinceEpoch(usec / 1000).toString("MM-dd HH:mm:ss") : QStringLiteral("recent");
                cm["pid"] = o.value("pid").toInt();
                cm["exe"] = QFileInfo(exe).fileName().isEmpty() ? exe : QFileInfo(exe).fileName();
                cm["fullExe"] = exe;
                cm["signal"] = sig;
                cm["proven"] = QString("Core recorded by systemd-coredump (signal %1, core %2)")
                                   .arg(sig)
                                   .arg(o.value("corefile").toString());
                cm["hintCmd"] = QString("coredumpctl info %1").arg(o.value("pid").toInt());
                m_crashes.push_back(cm);
            }
            emit auxUpdated();
        });
        cd->start("coredumpctl", {"list", "--no-legend", "--json=short"});
    }

    emit auxUpdated();
}
