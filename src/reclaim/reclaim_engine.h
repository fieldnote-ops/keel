#pragma once

#include <QFuture>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <atomic>

// Btrfs snapshot-aware, 3-tier risk-graded storage curator & parallel statx Disk Lens.
// Strictly protects active Mesa/Qt shader caches and never runs drop_caches.
class ReclaimEngine : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool scanning READ scanning NOTIFY changed)
    Q_PROPERTY(QString fsSummaryEn READ fsSummaryEn NOTIFY changed)
    Q_PROPERTY(QString fsSummaryZh READ fsSummaryZh NOTIFY changed)
    Q_PROPERTY(bool isBtrfsRoot READ isBtrfsRoot CONSTANT)
    Q_PROPERTY(double reclaimableSafeGiB READ reclaimableSafeGiB NOTIFY changed)
    Q_PROPERTY(double reclaimableRebuildGiB READ reclaimableRebuildGiB NOTIFY changed)
    Q_PROPERTY(QVariantList items READ items NOTIFY changed)
    Q_PROPERTY(QVariantList diskLens READ diskLens NOTIFY lensChanged)
    Q_PROPERTY(QString lensPath READ lensPath NOTIFY lensChanged)
    Q_PROPERTY(QString lastActionNote READ lastActionNote NOTIFY changed)

public:
    explicit ReclaimEngine(QObject *parent = nullptr);
    ~ReclaimEngine() override;

    bool scanning() const { return m_scanning; }
    QString fsSummaryEn() const { return m_fsSummaryEn; }
    QString fsSummaryZh() const { return m_fsSummaryZh; }
    bool isBtrfsRoot() const { return m_isBtrfs; }
    double reclaimableSafeGiB() const { return m_safeGiB; }
    double reclaimableRebuildGiB() const { return m_rebuildGiB; }
    QVariantList items() const { return m_items; }
    QVariantList diskLens() const { return m_diskLens; }
    QString lensPath() const { return m_lensPath; }
    QString lastActionNote() const { return m_lastActionNote; }

    Q_INVOKABLE void scan();
    Q_INVOKABLE void scanLens(const QString &dirPath);
    Q_INVOKABLE void cleanItem(const QString &itemId);
    Q_INVOKABLE void openInFolio(const QString &path);

signals:
    void changed();
    void lensChanged();
    void actionCompleted(const QString &note);

private:
    std::atomic<bool> m_shuttingDown{false};
    QFuture<void> m_scanFuture;
    QFuture<void> m_lensFuture;
    QFuture<void> m_cleanFuture;
    bool m_scanning = false;
    bool m_isBtrfs = false;
    QString m_fsSummaryEn;
    QString m_fsSummaryZh;
    double m_safeGiB = 0.0;
    double m_rebuildGiB = 0.0;
    QVariantList m_items;
    QVariantList m_diskLens;
    QString m_lensPath;
    QString m_lastActionNote;
};
