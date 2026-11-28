#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <vector>

// Persistent-FD zero-fork system posture collector for [1] Pulse and self-overhead footer.
class SysProbe : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString level READ level NOTIFY updated)
    Q_PROPERTY(QString headlineEn READ headlineEn NOTIFY updated)
    Q_PROPERTY(QString headlineZh READ headlineZh NOTIFY updated)
    Q_PROPERTY(QString detailEn READ detailEn NOTIFY updated)
    Q_PROPERTY(QString detailZh READ detailZh NOTIFY updated)
    Q_PROPERTY(int suggestedWorkspace READ suggestedWorkspace NOTIFY updated)

    Q_PROPERTY(int logicalCores READ logicalCores CONSTANT)
    Q_PROPERTY(QString cpuModel READ cpuModel CONSTANT)
    Q_PROPERTY(QString topologySummary READ topologySummary CONSTANT)
    Q_PROPERTY(double cpuBusyPct READ cpuBusyPct NOTIFY updated)
    Q_PROPERTY(double pCoreBusyPct READ pCoreBusyPct NOTIFY updated)
    Q_PROPERTY(double eCoreBusyPct READ eCoreBusyPct NOTIFY updated)
    Q_PROPERTY(double lpeCoreBusyPct READ lpeCoreBusyPct NOTIFY updated)
    Q_PROPERTY(bool hasHybridCores READ hasHybridCores CONSTANT)
    Q_PROPERTY(bool hasLpeCores READ hasLpeCores CONSTANT)
    Q_PROPERTY(double maxFreqGHz READ maxFreqGHz NOTIFY updated)
    Q_PROPERTY(double load1 READ load1 NOTIFY updated)
    Q_PROPERTY(double load5 READ load5 NOTIFY updated)
    Q_PROPERTY(double load15 READ load15 NOTIFY updated)
    Q_PROPERTY(QVariantList threadSeries READ threadSeries NOTIFY updated)
    Q_PROPERTY(QVariantList cpuHistory READ cpuHistory NOTIFY updated)

    Q_PROPERTY(double psiCpuSome10 READ psiCpuSome10 NOTIFY updated)
    Q_PROPERTY(double psiMemSome10 READ psiMemSome10 NOTIFY updated)
    Q_PROPERTY(double psiMemFull10 READ psiMemFull10 NOTIFY updated)
    Q_PROPERTY(double psiIoSome10 READ psiIoSome10 NOTIFY updated)
    Q_PROPERTY(double psiIoFull10 READ psiIoFull10 NOTIFY updated)

    Q_PROPERTY(double memTotalGiB READ memTotalGiB NOTIFY updated)
    Q_PROPERTY(double memAvailGiB READ memAvailGiB NOTIFY updated)
    Q_PROPERTY(double memAnonGiB READ memAnonGiB NOTIFY updated)
    Q_PROPERTY(double memPageCacheGiB READ memPageCacheGiB NOTIFY updated)
    Q_PROPERTY(double memSlabGiB READ memSlabGiB NOTIFY updated)
    Q_PROPERTY(double memZswapGiB READ memZswapGiB NOTIFY updated)
    Q_PROPERTY(double memFreeGiB READ memFreeGiB NOTIFY updated)
    Q_PROPERTY(double swapTotalGiB READ swapTotalGiB NOTIFY updated)
    Q_PROPERTY(double swapUsedGiB READ swapUsedGiB NOTIFY updated)

    Q_PROPERTY(double diskReadMBs READ diskReadMBs NOTIFY updated)
    Q_PROPERTY(double diskWriteMBs READ diskWriteMBs NOTIFY updated)
    Q_PROPERTY(double rootUsedGiB READ rootUsedGiB NOTIFY updated)
    Q_PROPERTY(double rootFreeGiB READ rootFreeGiB NOTIFY updated)
    Q_PROPERTY(double rootTotalGiB READ rootTotalGiB NOTIFY updated)
    Q_PROPERTY(QString rootFsType READ rootFsType CONSTANT)

    Q_PROPERTY(double netRxMBs READ netRxMBs NOTIFY updated)
    Q_PROPERTY(double netTxMBs READ netTxMBs NOTIFY updated)
    Q_PROPERTY(QString activeTunnel READ activeTunnel NOTIFY updated)

    Q_PROPERTY(bool hasBattery READ hasBattery CONSTANT)
    Q_PROPERTY(bool acOnline READ acOnline NOTIFY updated)
    Q_PROPERTY(int batteryPct READ batteryPct NOTIFY updated)
    Q_PROPERTY(double powerWatts READ powerWatts NOTIFY updated)
    Q_PROPERTY(QString batteryStatus READ batteryStatus NOTIFY updated)
    Q_PROPERTY(QString powerBriefEn READ powerBriefEn NOTIFY updated)
    Q_PROPERTY(QString powerBriefZh READ powerBriefZh NOTIFY updated)
    Q_PROPERTY(double cpuTempC READ cpuTempC NOTIFY updated)
    Q_PROPERTY(double nvmeTempC READ nvmeTempC NOTIFY updated)
    Q_PROPERTY(int fanRpm READ fanRpm NOTIFY updated)
    Q_PROPERTY(QString desktopPosture READ desktopPosture NOTIFY updated)

    // Walk-the-talk self-accountability metrics
    Q_PROPERTY(double selfCpuPct READ selfCpuPct NOTIFY updated)
    Q_PROPERTY(double selfRssMiB READ selfRssMiB NOTIFY updated)
    Q_PROPERTY(double selfUssMiB READ selfUssMiB NOTIFY updated)
    Q_PROPERTY(int selfReadsPerTick READ selfReadsPerTick NOTIFY updated)

public:
    enum CoreTier { TierP = 0, TierE = 1, TierLPE = 2 };

    explicit SysProbe(QObject *parent = nullptr);
    ~SysProbe() override;

    void sample();
    CoreTier tierForCpu(int cpu) const;
    QString tierLabelForCpu(int cpu) const;

    QString level() const { return m_level; }
    QString headlineEn() const { return m_headlineEn; }
    QString headlineZh() const { return m_headlineZh; }
    QString detailEn() const { return m_detailEn; }
    QString detailZh() const { return m_detailZh; }
    int suggestedWorkspace() const { return m_suggestedWorkspace; }

    int logicalCores() const { return static_cast<int>(m_cpuTiers.size()); }
    QString cpuModel() const { return m_cpuModel; }
    QString topologySummary() const { return m_topologySummary; }
    double cpuBusyPct() const { return m_cpuBusyPct; }
    double pCoreBusyPct() const { return m_pCoreBusyPct; }
    double eCoreBusyPct() const { return m_eCoreBusyPct; }
    double lpeCoreBusyPct() const { return m_lpeCoreBusyPct; }
    bool hasHybridCores() const { return m_hasHybrid; }
    bool hasLpeCores() const { return m_hasLpe; }
    double maxFreqGHz() const { return m_maxFreqGHz; }
    double load1() const { return m_load1; }
    double load5() const { return m_load5; }
    double load15() const { return m_load15; }
    QVariantList threadSeries() const { return m_threadSeries; }
    QVariantList cpuHistory() const { return m_cpuHistory; }

    double psiCpuSome10() const { return m_psiCpuSome10; }
    double psiMemSome10() const { return m_psiMemSome10; }
    double psiMemFull10() const { return m_psiMemFull10; }
    double psiIoSome10() const { return m_psiIoSome10; }
    double psiIoFull10() const { return m_psiIoFull10; }

    double memTotalGiB() const { return m_memTotalGiB; }
    double memAvailGiB() const { return m_memAvailGiB; }
    double memAnonGiB() const { return m_memAnonGiB; }
    double memPageCacheGiB() const { return m_memPageCacheGiB; }
    double memSlabGiB() const { return m_memSlabGiB; }
    double memZswapGiB() const { return m_memZswapGiB; }
    double memFreeGiB() const { return m_memFreeGiB; }
    double swapTotalGiB() const { return m_swapTotalGiB; }
    double swapUsedGiB() const { return m_swapUsedGiB; }

    double diskReadMBs() const { return m_diskReadMBs; }
    double diskWriteMBs() const { return m_diskWriteMBs; }
    double rootUsedGiB() const { return m_rootUsedGiB; }
    double rootFreeGiB() const { return m_rootFreeGiB; }
    double rootTotalGiB() const { return m_rootTotalGiB; }
    QString rootFsType() const { return m_rootFsType; }

    double netRxMBs() const { return m_netRxMBs; }
    double netTxMBs() const { return m_netTxMBs; }
    QString activeTunnel() const { return m_activeTunnel; }

    bool hasBattery() const { return m_hasBattery; }
    bool acOnline() const { return m_acOnline; }
    int batteryPct() const { return m_batteryPct; }
    double powerWatts() const { return m_powerWatts; }
    QString batteryStatus() const { return m_batteryStatus; }
    QString powerBriefEn() const { return m_powerBriefEn; }
    QString powerBriefZh() const { return m_powerBriefZh; }
    double cpuTempC() const { return m_cpuTempC; }
    double nvmeTempC() const { return m_nvmeTempC; }
    int fanRpm() const { return m_fanRpm; }
    QString desktopPosture() const { return m_desktopPosture; }

    double selfCpuPct() const { return m_selfCpuPct; }
    double selfRssMiB() const { return m_selfRssMiB; }
    double selfUssMiB() const { return m_selfUssMiB; }
    int selfReadsPerTick() const { return m_selfReadsPerTick; }

signals:
    void updated();

private:
    void initTopologyAndSensors();
    ssize_t preadFd(int fd, char *buf, size_t cap);
    void writeSharedBarJson();

    int m_fdStat = -1;
    int m_fdLoad = -1;
    int m_fdMem = -1;
    int m_fdPsiCpu = -1;
    int m_fdPsiMem = -1;
    int m_fdPsiIo = -1;
    int m_fdDisk = -1;
    int m_fdNet = -1;
    int m_fdSelfStat = -1;
    int m_fdSelfStatm = -1;
    int m_fdCpuTemp = -1;
    int m_fdNvmeTemp = -1;
    int m_fdFan = -1;
    int m_fdBatCap = -1;
    int m_fdBatPower = -1;
    int m_fdBatStatus = -1;
    int m_fdAcOnline = -1;
    int m_fdRapl = -1;
    int m_sampleTicks = 0;

    struct CpuJiffies {
        unsigned long long total = 0;
        unsigned long long idle = 0;
    };
    CpuJiffies m_prevTotalCpu;
    std::vector<CpuJiffies> m_prevCoreCpu;
    std::vector<CoreTier> m_cpuTiers;
    std::vector<std::vector<double>> m_coreRings;

    qint64 m_prevTickMs = 0;
    unsigned long long m_prevDiskReadSec = 0;
    unsigned long long m_prevDiskWriteSec = 0;
    unsigned long long m_prevNetRxBytes = 0;
    unsigned long long m_prevNetTxBytes = 0;
    unsigned long long m_prevSelfTicks = 0;
    unsigned long long m_prevRaplUj = 0;

    QString m_cpuModel;
    QString m_topologySummary;
    QString m_rootFsType = "linux";
    bool m_hasHybrid = false;
    bool m_hasLpe = false;
    bool m_hasBattery = false;

    QString m_level = "nominal";
    QString m_headlineEn;
    QString m_headlineZh;
    QString m_detailEn;
    QString m_detailZh;
    int m_suggestedWorkspace = 0;

    double m_cpuBusyPct = 0.0;
    double m_pCoreBusyPct = 0.0;
    double m_eCoreBusyPct = 0.0;
    double m_lpeCoreBusyPct = 0.0;
    double m_maxFreqGHz = 0.0;
    double m_load1 = 0.0, m_load5 = 0.0, m_load15 = 0.0;
    QVariantList m_threadSeries;
    QVariantList m_cpuHistory;

    double m_psiCpuSome10 = 0.0, m_psiMemSome10 = 0.0, m_psiMemFull10 = 0.0;
    double m_psiIoSome10 = 0.0, m_psiIoFull10 = 0.0;

    double m_memTotalGiB = 0.0, m_memAvailGiB = 0.0, m_memAnonGiB = 0.0;
    double m_memPageCacheGiB = 0.0, m_memSlabGiB = 0.0, m_memZswapGiB = 0.0, m_memFreeGiB = 0.0;
    double m_swapTotalGiB = 0.0, m_swapUsedGiB = 0.0;

    double m_diskReadMBs = 0.0, m_diskWriteMBs = 0.0;
    double m_rootUsedGiB = 0.0, m_rootFreeGiB = 0.0, m_rootTotalGiB = 0.0;

    double m_netRxMBs = 0.0, m_netTxMBs = 0.0;
    QString m_activeTunnel;

    bool m_acOnline = true;
    int m_batteryPct = 100;
    double m_powerWatts = 0.0;
    QString m_batteryStatus;
    QString m_powerBriefEn;
    QString m_powerBriefZh;
    double m_cpuTempC = 0.0;
    double m_cpuTempEma = 0.0;
    int m_hotWatchStreak = 0;
    int m_hotActionStreak = 0;
    double m_nvmeTempC = 0.0;
    int m_fanRpm = 0;
    QString m_desktopPosture;

    double m_selfCpuPct = 0.0;
    double m_selfRssMiB = 0.0;
    double m_selfUssMiB = 0.0;
    int m_selfReadsPerTick = 0;
    int m_readCounter = 0;
};
