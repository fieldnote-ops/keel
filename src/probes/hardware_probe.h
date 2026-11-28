#pragma once

#include <QObject>
#include <QSocketNotifier>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

struct udev;
struct udev_monitor;

// Core silicon health (battery wear, dual NVMe + PCIe link guard, thermals/fans)
// AND 8-family peripheral governance with zero-polling libudev netlink hotplug flight recorder.
class HardwareProbe : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap battery READ battery NOTIFY updated)
    Q_PROPERTY(QVariantList nvmeDrives READ nvmeDrives NOTIFY updated)
    Q_PROPERTY(QVariantList thermalZones READ thermalZones NOTIFY updated)
    Q_PROPERTY(QVariantList fans READ fans NOTIFY updated)
    Q_PROPERTY(int throttleEvents READ throttleEvents NOTIFY updated)
    Q_PROPERTY(QString powerProfile READ powerProfile NOTIFY updated)
    Q_PROPERTY(QVariantMap graphicsScanout READ graphicsScanout NOTIFY updated)

    Q_PROPERTY(QVariantList peripherals READ peripherals NOTIFY updated)
    Q_PROPERTY(QVariantList hotplugEvents READ hotplugEvents NOTIFY hotplugUpdated)
    Q_PROPERTY(int peripheralAlertCount READ peripheralAlertCount NOTIFY updated)
    Q_PROPERTY(QString actionStatus READ actionStatus NOTIFY actionFinished)

public:
    explicit HardwareProbe(QObject *parent = nullptr);
    ~HardwareProbe() override;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setPowerProfile(const QString &profile); // power-saver | balanced | performance
    Q_INVOKABLE void safeEjectBlock(const QString &devName);
    Q_INVOKABLE void restartSubsystem(const QString &target); // trackpad | audio | bluetooth | wifi

    QVariantMap battery() const { return m_battery; }
    QVariantList nvmeDrives() const { return m_nvmeDrives; }
    QVariantList thermalZones() const { return m_thermalZones; }
    QVariantList fans() const { return m_fans; }
    int throttleEvents() const { return m_throttleEvents; }
    QString powerProfile() const { return m_powerProfile; }
    QVariantMap graphicsScanout() const { return m_graphics; }

    QVariantList peripherals() const { return m_peripherals; }
    QVariantList hotplugEvents() const { return m_hotplugEvents; }
    int peripheralAlertCount() const { return m_peripheralAlerts; }
    QString actionStatus() const { return m_actionStatus; }

signals:
    void updated();
    void hotplugUpdated();
    void actionFinished();

private:
    void setupUdevMonitor();
    void onUdevEvent();
    void scanCoreSilicon();
    void scanPeripherals();

    udev *m_udev = nullptr;
    udev_monitor *m_udevMon = nullptr;
    QSocketNotifier *m_udevNotifier = nullptr;

    QVariantMap m_battery;
    QVariantList m_nvmeDrives;
    QVariantList m_thermalZones;
    QVariantList m_fans;
    int m_throttleEvents = 0;
    QString m_powerProfile = "balanced";
    QVariantMap m_graphics;
    int m_lastAcOnline = -1;

    QVariantList m_peripherals;
    QVariantList m_hotplugEvents;
    int m_peripheralAlerts = 0;
    QString m_actionStatus;
};
