#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class SysProbe;
class HardwareProbe;

// 3-Axis Kernel & Omarchy Field Notes (Live Reading × Contract/Cost × Reproducible CLI)
// for the global [I] X-Ray drawer AND the [6] Atlas interactive fieldbook.
class AtlasKnowledge : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString currentTopic READ currentTopic WRITE setCurrentTopic NOTIFY cardChanged)
    Q_PROPERTY(QVariantMap activeCard READ activeCard NOTIFY cardChanged)
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY chaptersChanged)

public:
    explicit AtlasKnowledge(const SysProbe *sys, const HardwareProbe *hw, QObject *parent = nullptr);

    QString currentTopic() const { return m_topic; }
    void setCurrentTopic(const QString &topic);
    QVariantMap activeCard() const;
    QVariantList chapters() const;

    Q_INVOKABLE void refreshLiveBindings();

signals:
    void cardChanged();
    void chaptersChanged();

private:
    const SysProbe *m_sys = nullptr;
    const HardwareProbe *m_hw = nullptr;
    QString m_topic = "pulse.psi";
};
