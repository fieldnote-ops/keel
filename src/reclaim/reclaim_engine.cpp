#include "reclaim_engine.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QtConcurrent>
#include <algorithm>
#include <set>
#include <sys/stat.h>

namespace {

struct DirStat {
    qint64 bytes = 0;
    int files = 0;
};

DirStat measureDirectory(const QString &rootPath, int maxEntries, const std::atomic<bool> &abortFlag) {
    DirStat out;
    if (abortFlag.load(std::memory_order_relaxed) || !QFileInfo::exists(rootPath))
        return out;
    std::set<std::pair<dev_t, ino_t>> seenInodes;
    QDirIterator it(rootPath, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);
    int visited = 0;
    while (it.hasNext() && visited < maxEntries && !abortFlag.load(std::memory_order_relaxed)) {
        const QString p = it.next();
        ++visited;
        struct stat st {};
        if (::lstat(p.toLocal8Bit().constData(), &st) == 0) {
            if (st.st_nlink > 1) {
                auto key = std::make_pair(st.st_dev, st.st_ino);
                if (!seenInodes.insert(key).second)
                    continue;
            }
            out.bytes += static_cast<qint64>(st.st_blocks) * 512LL;
            ++out.files;
        }
    }
    return out;
}

QString fmtBytes(qint64 b) {
    if (b >= 1024LL * 1024 * 1024)
        return QString("%1 GiB").arg(b / (1024.0 * 1024.0 * 1024.0), 0, 'f', 2);
    if (b >= 1024LL * 1024)
        return QString("%1 MiB").arg(b / (1024.0 * 1024.0), 0, 'f', 1);
    if (b >= 1024LL)
        return QString("%1 KiB").arg(b / 1024.0, 0, 'f', 0);
    return QString("%1 B").arg(b);
}

} // namespace

ReclaimEngine::ReclaimEngine(QObject *parent) : QObject(parent) {
    QFile mounts("/proc/mounts");
    if (mounts.open(QIODevice::ReadOnly)) {
        for (const QByteArray &raw : mounts.readAll().split('\n')) {
            const QStringList parts = QString::fromUtf8(raw).split(' ', Qt::SkipEmptyParts);
            if (parts.size() >= 3 && parts[1] == "/" && parts[2] == "btrfs") {
                m_isBtrfs = true;
                break;
            }
        }
    }
    m_lensPath = QDir::homePath();
    scan();
    scanLens(m_lensPath);
}

ReclaimEngine::~ReclaimEngine() {
    m_shuttingDown.store(true, std::memory_order_relaxed);
    if (m_scanFuture.isRunning())
        m_scanFuture.waitForFinished();
    if (m_lensFuture.isRunning())
        m_lensFuture.waitForFinished();
    if (m_cleanFuture.isRunning())
        m_cleanFuture.waitForFinished();
}

void ReclaimEngine::scan() {
    if (m_scanning || m_scanFuture.isRunning())
        return;
    m_scanning = true;
    emit changed();

    m_scanFuture = QtConcurrent::run([this]() {
        QVariantList found;
        qint64 safeTotal = 0;
        qint64 rebuildTotal = 0;
        const QString home = QDir::homePath();

        auto pushItem = [&](const QString &id, int tier, const QString &titleEn, const QString &titleZh,
                            qint64 bytes, int count, const QString &costEn, const QString &costZh,
                            const QString &cmd, const QString &userPath, bool privileged) {
            if (bytes <= 0 && count <= 0)
                return;
            if (tier == 1) safeTotal += bytes;
            else if (tier == 2) rebuildTotal += bytes;

            QVariantMap m;
            m["id"] = id;
            m["tier"] = tier; // 1: Safe, 2: Rebuildable, 3: Hygiene Audit
            m["titleEn"] = titleEn;
            m["titleZh"] = titleZh;
            m["bytes"] = bytes;
            m["sizeText"] = bytes > 0 ? fmtBytes(bytes) : QString("%1 items").arg(count);
            m["count"] = count;
            m["costEn"] = costEn;
            m["costZh"] = costZh;
            m["command"] = cmd;
            m["userPath"] = userPath;
            m["privileged"] = privileged;
            found.push_back(m);
        };

        // Tier 1: Pacman cache (/var/cache/pacman/pkg)
        const DirStat pkgStat = measureDirectory("/var/cache/pacman/pkg", 15000, m_shuttingDown);
        if (pkgStat.bytes > 64LL * 1024 * 1024) {
            pushItem("pacman-cache", 1,
                     "Pacman package tarball archive (keep latest 2 versions)",
                     "Pacman 软件包历史归档（保留最近 2 个版本以便回滚）",
                     pkgStat.bytes / 2, pkgStat.files,
                     "Zero runtime impact; retains 2 rollback versions per package",
                     "零运行时副作用；每个已装包仍保留最近 2 版供降级",
                     "pkexec paccache -rk2 && pkexec paccache -ruk0",
                     {}, true);
        }

        // Tier 1: Systemd journal (/var/log/journal)
        const DirStat jrnlStat = measureDirectory("/var/log/journal", 10000, m_shuttingDown);
        if (jrnlStat.bytes > 200LL * 1024 * 1024) {
            pushItem("systemd-journal", 1,
                     "Systemd archived binary journals (> 14 days / > 200 MiB)",
                     "Systemd 历史归档二进制日志（保留最近 14 天）",
                     jrnlStat.bytes - 150LL * 1024 * 1024, jrnlStat.files,
                     "Recent 14 days of diagnostic logs remain intact",
                     "完整保留近 14 天诊断日志，不影响故障排查",
                     "pkexec journalctl --vacuum-time=14d",
                     {}, true);
        }

        // Tier 1: Coredumps (/var/lib/systemd/coredump)
        const DirStat coreStat = measureDirectory("/var/lib/systemd/coredump", 2000, m_shuttingDown);
        if (coreStat.bytes > 1024 * 1024) {
            pushItem("systemd-coredumps", 1,
                     "Historical crash core dumps (/var/lib/systemd/coredump)",
                     "历史崩溃核心转储镜像 (/var/lib/systemd/coredump)",
                     coreStat.bytes, coreStat.files,
                     "Inspect recent crashes in [3] Trace before purging",
                     "清理前建议先在 [3]「剖析」确认无待分析崩溃",
                     "pkexec systemd-tmpfiles --clean",
                     {}, true);
        }

        // Tier 1: User Trash
        const QString trashFiles = home + "/.local/share/Trash/files";
        const DirStat trashStat = measureDirectory(trashFiles, 10000, m_shuttingDown);
        if (trashStat.bytes > 1024 * 1024) {
            pushItem("xdg-trash", 1,
                     "User Trash bin (~/.local/share/Trash)",
                     "用户回收站残留文件 (~/.local/share/Trash)",
                     trashStat.bytes, trashStat.files,
                     "Permanently removes items already placed in Trash",
                     "永久移除回收站内已删除文件，立即释放空间",
                     "rm -rf ~/.local/share/Trash/{files,info}/*",
                     trashFiles, false);
        }

        // Tier 1: Orphan perf.data* scratch dumps in $HOME
        qint64 perfBytes = 0;
        int perfFiles = 0;
        QDir homeDir(home);
        for (const QFileInfo &fi : homeDir.entryInfoList({"perf.data*", "out.perf", "out.folded"}, QDir::Files | QDir::Hidden)) {
            perfBytes += fi.size();
            ++perfFiles;
        }
        if (perfBytes > 0) {
            pushItem("home-perf-scratch", 1,
                     "Stray profiling scratch files in ~ (perf.data*)",
                     "主目录散落的历史采样临时文件 (perf.data*)",
                     perfBytes, perfFiles,
                     "Leftover manual perf dumps; safe to remove",
                     "手动采样遗留的临时数据，可安全清理",
                     "rm -f ~/perf.data* ~/out.perf ~/out.folded",
                     {}, false);
        }

        // Tier 2: Developer package caches (explicitly NEVER touching mesa_shader_cache or qtshadercache!)
        struct CacheSpec {
            const char *id;
            QString path;
            const char *en;
            const char *zh;
            const char *cmd;
        };
        const QVector<CacheSpec> devCaches{
            {"uv-cache", home + "/.cache/uv",
             "uv Python wheel & archive cache (~/.cache/uv)",
             "uv Python 包下载与构建缓存 (~/.cache/uv)",
             "uv cache clean"},
            {"cargo-cache", home + "/.cargo/registry/cache",
             "Cargo crate tarball cache (~/.cargo/registry/cache)",
             "Rust Cargo 源码包下载缓存 (~/.cargo/registry/cache)",
             "rm -rf ~/.cargo/registry/cache/*"},
            {"pip-cache", home + "/.cache/pip",
             "pip download cache (~/.cache/pip)",
             "pip 历史下载缓存 (~/.cache/pip)",
             "rm -rf ~/.cache/pip/*"},
            {"pnpm-store", home + "/.local/share/pnpm/store",
             "pnpm content-addressable store",
             "pnpm 全局内容寻址包缓存",
             "pnpm store prune"},
            {"go-build", home + "/.cache/go-build",
             "Go compiler object cache (~/.cache/go-build)",
             "Go 编译中间产物缓存 (~/.cache/go-build)",
             "go clean -cache"}
        };
        for (const auto &c : devCaches) {
            const DirStat st = measureDirectory(c.path, 25000, m_shuttingDown);
            if (st.bytes > 16LL * 1024 * 1024) {
                pushItem(c.id, 2, c.en, c.zh, st.bytes, st.files,
                         "Rebuildable: re-downloads or recompiles on next build (GPU/Qt shader caches stay untouched)",
                         "可重建缓存：下次构建时按需重下或重编（已严格避开 GPU 与 Qt 着色器缓存）",
                         c.cmd, c.path, false);
            }
        }

        // Tier 2: Stale Rust `target/` & CMake `build/` directories (> 14 days untouched)
        const qint64 cutoffSecs = QDateTime::currentSecsSinceEpoch() - 14LL * 86400;
        for (const QString &wsRoot : {home + "/Work", home + "/Projects", home + "/work"}) {
            if (m_shuttingDown.load(std::memory_order_relaxed) || !QFileInfo::exists(wsRoot))
                continue;
            QDirIterator dit(wsRoot, {"target", "build"}, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
            int checked = 0;
            while (dit.hasNext() && checked < 60 && !m_shuttingDown.load(std::memory_order_relaxed)) {
                const QString dpath = dit.next();
                if (dpath.contains("/.cargo/") || dpath.contains("/node_modules/") || dpath.count('/') > 8)
                    continue;
                const bool isRustTarget = QFileInfo::exists(QFileInfo(dpath).dir().filePath("Cargo.toml"));
                const bool isCmakeBuild = QFileInfo::exists(dpath + "/CMakeCache.txt");
                if (!isRustTarget && !isCmakeBuild)
                    continue;
                ++checked;
                const QFileInfo dfi(dpath);
                if (dfi.lastModified().toSecsSinceEpoch() < cutoffSecs) {
                    const DirStat st = measureDirectory(dpath, 18000, m_shuttingDown);
                    if (st.bytes > 64LL * 1024 * 1024) {
                        const QString projName = QFileInfo(dpath).dir().dirName();
                        pushItem("stale-" + projName + "-" + dfi.fileName(), 2,
                                 QString("Dormant build dir: %1/%2 (>14d idle)").arg(projName, dfi.fileName()),
                                 QString("闲置超 14 天的项目构建产物：%1/%2").arg(projName, dfi.fileName()),
                                 st.bytes, st.files,
                                 "Source code untouched; rebuilds via cargo/cmake when needed",
                                 "绝不触碰源码；后续开发该仓库时重新编译即可",
                                 QString("rm -rf '%1'").arg(dpath),
                                 dpath, false);
                    }
                }
            }
        }

        // Tier 3: Broken ~/.local/share/applications/*.desktop & ~/.config/systemd/user/*.service hygiene audit
        int brokenDesktop = 0;
        QDir appDir(home + "/.local/share/applications");
        for (const QFileInfo &fi : appDir.entryInfoList({"*.desktop"}, QDir::Files)) {
            QFile f(fi.filePath());
            if (!f.open(QIODevice::ReadOnly))
                continue;
            while (!f.atEnd()) {
                const QString ln = QString::fromUtf8(f.readLine()).trimmed();
                if (ln.startsWith("Exec=")) {
                    QString bin = ln.mid(5).trimmed().section(' ', 0, 0);
                    bin.remove('"');
                    if (!bin.isEmpty() && !bin.startsWith('/') && QStandardPaths::findExecutable(bin).isEmpty())
                        ++brokenDesktop;
                    else if (bin.startsWith('/') && !QFileInfo::exists(bin))
                        ++brokenDesktop;
                    break;
                }
            }
        }
        if (brokenDesktop > 0) {
            pushItem("broken-desktop-entries", 3,
                     QString("%1 broken .desktop launcher(s) pointing to missing binaries").arg(brokenDesktop),
                     QString("发现 %1 个指向缺失二进制的失效 .desktop 启动器").arg(brokenDesktop),
                     0, brokenDesktop,
                     "Review manually in ~/.local/share/applications before deleting",
                     "仅提示审阅，建议确认对应应用已弃用后再移除",
                     "ls -la ~/.local/share/applications",
                     appDir.path(), false);
        }

        const QString btrfsEn = m_isBtrfs
            ? "Root is Btrfs (CoW): deleting files pinned by older Limine snapshots frees space only after those snapshots age out."
            : "Standard POSIX filesystem: unlinking files releases blocks immediately once no open FD remains.";
        const QString btrfsZh = m_isBtrfs
            ? "当前根分区为 Btrfs 写时复制文件系统：若大文件同时被历史 Limine 系统快照引用，需待对应旧快照轮转后物理块才会彻底释放。Mesa/Qt 热着色器缓存已默认锁定保护。"
            : "标准文件系统：删除无句柄占用的文件将立即释放物理空间。Mesa/Qt 热着色器缓存已默认锁定保护。";

        if (m_shuttingDown.load(std::memory_order_relaxed))
            return;

        QMetaObject::invokeMethod(this, [this, found, safeTotal, rebuildTotal, btrfsEn, btrfsZh]() {
            m_items = found;
            m_safeGiB = safeTotal / (1024.0 * 1024.0 * 1024.0);
            m_rebuildGiB = rebuildTotal / (1024.0 * 1024.0 * 1024.0);
            m_fsSummaryEn = btrfsEn;
            m_fsSummaryZh = btrfsZh;
            m_scanning = false;
            emit changed();
        }, Qt::QueuedConnection);
    });
}

void ReclaimEngine::scanLens(const QString &dirPath) {
    if (m_lensFuture.isRunning())
        return;
    const QString target = dirPath.isEmpty() ? QDir::homePath() : dirPath;
    if (!QFileInfo(target).isDir())
        return;
    m_lensPath = target;

    m_lensFuture = QtConcurrent::run([this, target]() {
        struct EntryRow {
            QString name;
            QString path;
            qint64 bytes = 0;
            bool isDir = false;
        };
        QVector<EntryRow> rows;
        qint64 sumBytes = 0;
        QDir dir(target);
        for (const QFileInfo &fi : dir.entryInfoList(QDir::Dirs | QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
            if (m_shuttingDown.load(std::memory_order_relaxed))
                return;
            qint64 sz = 0;
            if (fi.isDir()) {
                sz = measureDirectory(fi.filePath(), 8000, m_shuttingDown).bytes;
            } else {
                sz = fi.size();
            }
            if (sz > 512 * 1024) {
                rows.push_back({fi.fileName(), fi.filePath(), sz, fi.isDir()});
                sumBytes += sz;
            }
        }
        std::sort(rows.begin(), rows.end(), [](const EntryRow &a, const EntryRow &b) { return a.bytes > b.bytes; });

        QVariantList out;
        for (int i = 0; i < std::min<int>(18, rows.size()); ++i) {
            QVariantMap m;
            m["name"] = rows[i].name;
            m["path"] = rows[i].path;
            m["bytes"] = rows[i].bytes;
            m["sizeText"] = fmtBytes(rows[i].bytes);
            m["isDir"] = rows[i].isDir;
            m["ratio"] = sumBytes > 0 ? static_cast<double>(rows[i].bytes) / sumBytes : 0.0;
            out.push_back(m);
        }

        if (m_shuttingDown.load(std::memory_order_relaxed))
            return;

        QMetaObject::invokeMethod(this, [this, out]() {
            m_diskLens = out;
            emit lensChanged();
        }, Qt::QueuedConnection);
    });
}

void ReclaimEngine::cleanItem(const QString &itemId) {
    for (const QVariant &v : m_items) {
        const QVariantMap m = v.toMap();
        if (m.value("id").toString() != itemId)
            continue;
        const int tier = m.value("tier").toInt();
        if (tier == 3) {
            openInFolio(m.value("userPath").toString());
            return;
        }
        const bool priv = m.value("privileged").toBool();
        const QString userPath = m.value("userPath").toString();
        const QString cmd = m.value("command").toString();

        if (!priv && itemId == "home-perf-scratch") {
            if (m_cleanFuture.isRunning())
                return;
            const QString szText = m.value("sizeText").toString();
            m_cleanFuture = QtConcurrent::run([this, szText]() {
                QDir homeDir(QDir::homePath());
                int removed = 0;
                for (const QFileInfo &fi : homeDir.entryInfoList({"perf.data*", "out.perf", "out.folded"}, QDir::Files | QDir::Hidden)) {
                    if (QFile::remove(fi.filePath()))
                        ++removed;
                }
                if (m_shuttingDown.load(std::memory_order_relaxed))
                    return;
                QMetaObject::invokeMethod(this, [this, szText, removed]() {
                    m_lastActionNote = QString("Reclaimed %1 (%2 perf scratch file(s))").arg(szText).arg(removed);
                    emit actionCompleted(m_lastActionNote);
                    scan();
                    emit changed();
                }, Qt::QueuedConnection);
            });
            return;
        }

        if (!priv && !userPath.isEmpty() && userPath.startsWith(QDir::homePath() + "/")) {
            if (m_cleanFuture.isRunning())
                return;
            const QString szText = m.value("sizeText").toString();
            m_cleanFuture = QtConcurrent::run([this, itemId, userPath, szText]() {
                if (itemId == "xdg-trash") {
                    QDir(QDir::homePath() + "/.local/share/Trash/files").removeRecursively();
                    QDir(QDir::homePath() + "/.local/share/Trash/info").removeRecursively();
                    QDir().mkpath(QDir::homePath() + "/.local/share/Trash/files");
                    QDir().mkpath(QDir::homePath() + "/.local/share/Trash/info");
                } else {
                    QDir(userPath).removeRecursively();
                }
                if (m_shuttingDown.load(std::memory_order_relaxed))
                    return;
                QMetaObject::invokeMethod(this, [this, szText, userPath]() {
                    m_lastActionNote = QString("Reclaimed %1 (%2)").arg(szText, userPath);
                    emit actionCompleted(m_lastActionNote);
                    scan();
                    emit changed();
                }, Qt::QueuedConnection);
            });
            return;
        }

        if (priv) {
            QProcess *proc = new QProcess(this);
            connect(proc, &QProcess::finished, this, [this, proc, cmd](int code, QProcess::ExitStatus) {
                proc->deleteLater();
                m_lastActionNote = (code == 0) ? ("Completed: " + cmd) : ("Canceled or failed: " + cmd);
                emit actionCompleted(m_lastActionNote);
                scan();
                emit changed();
            });
            if (itemId == "systemd-journal")
                proc->start("pkexec", {"journalctl", "--vacuum-time=14d"});
            else if (itemId == "pacman-cache")
                proc->start("pkexec", {"sh", "-c", "paccache -rk2 || true; paccache -ruk0 || true"});
            else if (itemId == "systemd-coredumps")
                proc->start("pkexec", {"systemd-tmpfiles", "--clean"});
        }
        return;
    }
}

void ReclaimEngine::openInFolio(const QString &path) {
    if (path.isEmpty())
        return;
    const QString fm = !QStandardPaths::findExecutable("folio").isEmpty() ? "folio" : "xdg-open";
    QProcess::startDetached(fm, {path});
}
