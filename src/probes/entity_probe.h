#pragma once

#include <QFuture>
#include <QHash>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <atomic>

class SysProbe;

// Unified 3-lens entity locator: Coalitions (cgroup + Hyprland windows + ports),
// Processes (tree + P/E/LP-E core residency + PSS), and Systemd Units (user + system + journal).
class EntityProbe : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList coalitions READ coalitions NOTIFY updated)
    Q_PROPERTY(QVariantList processes READ processes NOTIFY updated)
    Q_PROPERTY(QVariantList services READ services NOTIFY updated)
    Q_PROPERTY(int totalProcessCount READ totalProcessCount NOTIFY updated)
    Q_PROPERTY(int failedUnitCount READ failedUnitCount NOTIFY updated)
    Q_PROPERTY(QString filterQuery READ filterQuery WRITE setFilterQuery NOTIFY filterChanged)
    Q_PROPERTY(QString sortBy READ sortBy NOTIFY sortChanged)
    Q_PROPERTY(bool sortAsc READ sortAsc NOTIFY sortChanged)
    Q_PROPERTY(QString lastActionMessage READ lastActionMessage NOTIFY actionFeedback)
    Q_PROPERTY(QVariantList selectedLogs READ selectedLogs NOTIFY logsUpdated)

public:
    explicit EntityProbe(const SysProbe *sysProbe, QObject *parent = nullptr);
    ~EntityProbe() override;

    void refresh();

    static QString unescapeSystemdUnit(const QString &unit);
    static QString humanizeCoalitionName(const QString &unit, const QString &comm, const QString &appClass = {});

    QVariantList coalitions() const { return m_filteredCoalitions; }
    QVariantList processes() const { return m_filteredProcesses; }
    QVariantList services() const { return m_filteredServices; }
    int totalProcessCount() const { return m_totalProcesses; }
    int failedUnitCount() const { return m_failedUnits; }
    QString filterQuery() const { return m_filter; }
    void setFilterQuery(const QString &q);
    QString sortBy() const { return m_sortBy; }
    bool sortAsc() const { return m_sortAsc; }
    Q_INVOKABLE void toggleSort(const QString &column);
    QString lastActionMessage() const { return m_lastActionMsg; }
    QVariantList selectedLogs() const { return m_selectedLogs; }

    Q_INVOKABLE QVariantList whoOwns(const QString &query) const;
    Q_INVOKABLE void loadUnitLogs(const QString &unitName, bool userScope);
    Q_INVOKABLE bool focusHyprlandWindow(int pid);
    Q_INVOKABLE bool sendProcessSignal(int pid, const QString &action); // term | kill | freeze | resume
    Q_INVOKABLE bool controlUserService(const QString &unitName, const QString &action); // restart | stop | start
    Q_INVOKABLE void pickActiveWindow();

signals:
    void updated();
    void filterChanged();
    void sortChanged();
    void actionFeedback();
    void logsUpdated();

private:
    struct UnitStats {
        double pssMiB = 0.0;
        double cpuPct = 0.0;
        QString portsText;
    };
    struct ScanResult {
        QHash<int, quint64> nextTicks;
        qint64 nowMs = 0;
        int totalProcesses = 0;
        QVariantList coalitions;
        QVariantList processes;
        QHash<QString, UnitStats> unitStats;
    };

    static ScanResult runBackgroundScan(const QHash<int, quint64> &prevTicks, qint64 prevMs,
                                        const QVector<QString> &cpuTierLabels);
    void commitScanResult(ScanResult &&res);
    void applyFilterAndSort();
    static QByteArray queryHyprlandSocket(const QByteArray &cmd);

    const SysProbe *m_sysProbe = nullptr;
    QHash<int, quint64> m_prevPidTicks;
    qint64 m_prevRefreshMs = 0;

    QVariantList m_allCoalitions;
    QVariantList m_allProcesses;
    QVariantList m_allServices;
    QVariantList m_filteredCoalitions;
    QVariantList m_filteredProcesses;
    QVariantList m_filteredServices;
    QVariantList m_selectedLogs;

    int m_totalProcesses = 0;
    int m_failedUnits = 0;
    QString m_filter;
    QString m_sortBy = "score"; // score | cpu | pss | name
    bool m_sortAsc = false;
    QString m_lastActionMsg;

    std::atomic<bool> m_shuttingDown{false};
    QFuture<void> m_scanFuture;
};
