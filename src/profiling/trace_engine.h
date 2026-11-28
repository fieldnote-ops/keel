#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <vector>

class SysProbe;

struct FlameFrame {
    QString name;
    int depth = 0;
    double x0 = 0.0; // normalized [0, 1]
    double w = 1.0;  // normalized width
    qint64 samples = 0;
};

// Surgical performance profiler, flame-graph builder, wakeup inspector,
// boot waterfall reader, and crash/OOM forensics engine.
class TraceEngine : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool capturing READ capturing NOTIFY stateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged)
    Q_PROPERTY(QString statusTextZh READ statusTextZh NOTIFY stateChanged)
    Q_PROPERTY(QString previewCommand READ previewCommand NOTIFY stateChanged)
    Q_PROPERTY(qint64 totalSamples READ totalSamples NOTIFY flameChanged)
    Q_PROPERTY(int frameCount READ frameCount NOTIFY flameChanged)
    Q_PROPERTY(QVariantList topFunctions READ topFunctions NOTIFY flameChanged)
    Q_PROPERTY(QVariantList wakeups READ wakeups NOTIFY auxUpdated)
    Q_PROPERTY(QVariantList bootStages READ bootStages NOTIFY auxUpdated)
    Q_PROPERTY(bool bootHasSleepDrift READ bootHasSleepDrift NOTIFY auxUpdated)
    Q_PROPERTY(QVariantList crashes READ crashes NOTIFY auxUpdated)
    Q_PROPERTY(QVariantMap toolsAvailable READ toolsAvailable CONSTANT)

public:
    explicit TraceEngine(const SysProbe *sysProbe, QObject *parent = nullptr);
    ~TraceEngine() override;

    bool capturing() const { return m_capturing; }
    QString statusText() const { return m_statusText; }
    QString statusTextZh() const { return m_statusTextZh.isEmpty() ? m_statusText : m_statusTextZh; }
    QString previewCommand() const { return m_previewCommand; }
    qint64 totalSamples() const { return m_totalSamples; }
    int frameCount() const { return static_cast<int>(m_frames.size()); }
    QVariantList topFunctions() const { return m_topFunctions; }
    QVariantList wakeups() const { return m_wakeups; }
    QVariantList bootStages() const { return m_bootStages; }
    bool bootHasSleepDrift() const { return m_bootHasSleepDrift; }
    QVariantList crashes() const { return m_crashes; }
    QVariantMap toolsAvailable() const { return m_tools; }

    static QVariantList parseBootTimeOutput(const QString &out, bool *hasSleepDrift = nullptr);

    const std::vector<FlameFrame> &frames() const { return m_frames; }

    Q_INVOKABLE void refreshAux(); // wakeups + boot waterfall + crashes
    Q_INVOKABLE void captureLiveSnapshotFlame(); // zero-root instant /proc/<pid>/wchan & kernel stack snapshot!
    Q_INVOKABLE void capturePerfPid(int pid, int seconds);
    Q_INVOKABLE void captureSystemPrivileged(const QString &mode, int seconds); // oncpu | offcpu
    Q_INVOKABLE void loadFoldedText(const QString &foldedText);

signals:
    void stateChanged();
    void flameChanged();
    void auxUpdated();

private:
    void detectTools();
    void buildFlameFromFolded(const QStringList &foldedLines);

    const SysProbe *m_sysProbe = nullptr;
    bool m_capturing = false;
    QString m_statusText;
    QString m_statusTextZh;
    QString m_previewCommand;
    qint64 m_totalSamples = 0;
    std::vector<FlameFrame> m_frames;
    QVariantList m_topFunctions;
    QVariantList m_wakeups;
    QVariantList m_bootStages;
    bool m_bootHasSleepDrift = false;
    QVariantList m_crashes;
    QVariantMap m_tools;
};
