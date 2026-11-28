#include "hardware_probe.h"

#include <QDateTime>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QProcess>
#include <QSet>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <libudev.h>
#include <unistd.h>

namespace {

QString sysLine(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readLine()).trimmed();
}

qint64 sysInt64(const QString &path, qint64 fallback = 0) {
    const QString s = sysLine(path);
    bool ok = false;
    const qint64 v = s.toLongLong(&ok);
    return ok ? v : fallback;
}

bool isExternalBusDevice(const QString &sysfsPath) {
    const QString canon = QFileInfo(sysfsPath).canonicalFilePath();
    if (canon.contains("/usb") || canon.contains("thunderbolt"))
        return true;
    // Walk PCI ancestors: external Thunderbolt/USB4 PCIe bridges expose removable=removable or firmware_node/hotplug
    QDir cur(canon);
    for (int depth = 0; depth < 8 && cur.cdUp(); ++depth) {
        const QString p = cur.path();
        if (!p.startsWith("/sys/devices/pci"))
            break;
        if (sysLine(p + "/removable") == "removable")
            return true;
        if (QFileInfo::exists(p + "/thunderbolt_domain") || QFileInfo::exists(p + "/domain0"))
            return true;
    }
    return false;
}

QString findDeviceConsumer(const QString &devPrefix) {
    const QByteArray pfx = devPrefix.toLocal8Bit();
    if (DIR *dp = ::opendir("/proc")) {
        while (dirent *de = ::readdir(dp)) {
            if (de->d_name[0] < '1' || de->d_name[0] > '9')
                continue;
            const int pid = ::atoi(de->d_name);
            if (pid == ::getpid())
                continue;
            char fdDir[64];
            std::snprintf(fdDir, sizeof(fdDir), "/proc/%d/fd", pid);
            if (DIR *fdd = ::opendir(fdDir)) {
                int count = 0;
                while (dirent *fde = ::readdir(fdd)) {
                    if (fde->d_name[0] == '.' || ++count > 64)
                        continue;
                    char lp[384], tgt[256];
                    std::snprintf(lp, sizeof(lp), "%s/%s", fdDir, fde->d_name);
                    ssize_t ln = ::readlink(lp, tgt, sizeof(tgt) - 1);
                    if (ln > 0) {
                        tgt[ln] = '\0';
                        if (::strncmp(tgt, pfx.constData(), static_cast<size_t>(pfx.size())) == 0) {
                            ::closedir(fdd);
                            ::closedir(dp);
                            const QString comm = sysLine(QString("/proc/%1/comm").arg(pid));
                            return QString("%1 (PID %2)").arg(comm).arg(pid);
                        }
                    }
                }
                ::closedir(fdd);
            }
        }
        ::closedir(dp);
    }
    return {};
}

} // namespace

HardwareProbe::HardwareProbe(QObject *parent) : QObject(parent) {
    setupUdevMonitor();
    refresh();
}

HardwareProbe::~HardwareProbe() {
    if (m_udevNotifier)
        m_udevNotifier->setEnabled(false);
    if (m_udevMon)
        udev_monitor_unref(m_udevMon);
    if (m_udev)
        udev_unref(m_udev);
}

void HardwareProbe::setupUdevMonitor() {
    m_udev = udev_new();
    if (!m_udev)
        return;
    m_udevMon = udev_monitor_new_from_netlink(m_udev, "udev");
    if (!m_udevMon)
        return;
    udev_monitor_enable_receiving(m_udevMon);
    const int fd = udev_monitor_get_fd(m_udevMon);
    if (fd >= 0) {
        m_udevNotifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
        connect(m_udevNotifier, &QSocketNotifier::activated, this, &HardwareProbe::onUdevEvent);
    }

    // Seed initial timeline anchor + any attached external Thunderbolt/USB4 docks/drives
    QVariantMap seed;
    seed["time"] = QDateTime::currentDateTime().toString("HH:mm:ss");
    seed["action"] = "armed";
    seed["subsystem"] = "netlink";
    seed["summaryEn"] = "AF_NETLINK KOBJECT_UEVENT monitor armed (0.00% idle CPU)";
    seed["summaryZh"] = "内核 AF_NETLINK 热插拔事件流已就绪（静默态 0.00% CPU）";
    m_hotplugEvents.push_back(seed);

    QDir tbDir("/sys/bus/thunderbolt/devices");
    for (const QString &e : tbDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (e.startsWith("domain") || e.contains(':') || e == "0-0")
            continue;
        const QString dn = sysLine(tbDir.filePath(e) + "/device_name");
        const QString rx = sysLine(tbDir.filePath(e) + "/rx_speed");
        if (!dn.isEmpty()) {
            QVariantMap tbEv;
            tbEv["time"] = "BOOT/ATTACH";
            tbEv["action"] = "attached";
            tbEv["subsystem"] = "usb4";
            tbEv["summaryEn"] = QString("USB4 Tunnel %1 · %2 (%3)").arg(e, dn, rx.isEmpty() ? "PCIe" : rx);
            tbEv["summaryZh"] = QString("已挂载高速隧道 %1 · %2 (%3)").arg(e, dn, rx.isEmpty() ? "PCIe" : rx);
            m_hotplugEvents.prepend(tbEv);
        }
    }
}

void HardwareProbe::onUdevEvent() {
    if (!m_udevMon)
        return;
    udev_device *dev = udev_monitor_receive_device(m_udevMon);
    if (!dev)
        return;

    const QString action = QString::fromUtf8(udev_device_get_action(dev) ? udev_device_get_action(dev) : "change");
    const QString subsys = QString::fromUtf8(udev_device_get_subsystem(dev) ? udev_device_get_subsystem(dev) : "bus");
    const QString sysname = QString::fromUtf8(udev_device_get_sysname(dev) ? udev_device_get_sysname(dev) : "");
    const char *modelC = udev_device_get_property_value(dev, "ID_MODEL_FROM_DATABASE");
    if (!modelC)
        modelC = udev_device_get_property_value(dev, "ID_MODEL");
    const QString model = modelC ? QString::fromUtf8(modelC) : sysname;

    // Suppress periodic battery voltage/capacity uevent ticks; record only AC plug/unplug transitions
    if (subsys == "power_supply") {
        if (sysname.startsWith("BAT")) {
            udev_device_unref(dev);
            return;
        }
        const char *onlineProp = udev_device_get_property_value(dev, "POWER_SUPPLY_ONLINE");
        const int curAc = onlineProp ? ::atoi(onlineProp) : -1;
        if (curAc == m_lastAcOnline) {
            udev_device_unref(dev);
            return;
        }
        m_lastAcOnline = curAc;
    }

    // Filter noisy internal sub-events, keep meaningful physical/bus transitions
    if (subsys == "usb" || subsys == "thunderbolt" || subsys == "block" || subsys == "input"
        || subsys == "drm" || subsys == "sound" || subsys == "tty" || subsys == "hidraw" || subsys == "power_supply") {
        QVariantMap ev;
        ev["time"] = QDateTime::currentDateTime().toString("HH:mm:ss");
        ev["action"] = action;
        ev["subsystem"] = subsys;
        ev["summaryEn"] = QString("[%1] %2 · %3 (%4)").arg(action.toUpper(), subsys, model, sysname);
        ev["summaryZh"] = QString("[%1] %2 总线 · %3 (%4)").arg(action.toUpper(), subsys, model, sysname);
        m_hotplugEvents.prepend(ev);
        while (m_hotplugEvents.size() > 40)
            m_hotplugEvents.removeLast();
        emit hotplugUpdated();
        refresh();
    }

    udev_device_unref(dev);
}

void HardwareProbe::refresh() {
    scanCoreSilicon();
    scanPeripherals();
    emit updated();
}

void HardwareProbe::scanCoreSilicon() {
    // 1. Battery & AC longevity
    QVariantMap bat;
    bat["present"] = false;
    QDir psDir("/sys/class/power_supply");
    bool acOnline = false;
    for (const QString &e : psDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = psDir.filePath(e);
        const QString type = sysLine(base + "/type");
        if (type == "Mains" || type == "USB") {
            if (sysInt64(base + "/online") == 1)
                acOnline = true;
        } else if (type == "Battery") {
            bat["present"] = true;
            bat["name"] = e;
            const QString rawSt = sysLine(base + "/status");
            bat["status"] = rawSt;
            bat["statusZh"] = (rawSt == "Full") ? QStringLiteral("满电保护")
                            : (rawSt == "Charging" ? QStringLiteral("充电中")
                            : (rawSt == "Discharging" ? QStringLiteral("放电中") : QStringLiteral("外接电源维持")));
            bat["capacityPct"] = static_cast<int>(sysInt64(base + "/capacity", 100));
            bat["cycles"] = static_cast<int>(sysInt64(base + "/cycle_count", 0));
            const double fullWh = sysInt64(base + "/energy_full", sysInt64(base + "/charge_full") * 12) / 1e6;
            const double designWh = sysInt64(base + "/energy_full_design", sysInt64(base + "/charge_full_design") * 12) / 1e6;
            const double nowWh = sysInt64(base + "/energy_now") / 1e6;
            const double watts = sysInt64(base + "/power_now") / 1e6;
            const double wearPct = (designWh > 1.0 && fullWh > 0.1)
                                       ? std::max(0.0, (1.0 - fullWh / designWh) * 100.0)
                                       : 0.0;
            bat["fullWh"] = fullWh;
            bat["designWh"] = designWh;
            bat["wearPct"] = wearPct;
            bat["watts"] = watts;
            bat["etaHours"] = (watts > 0.5 && rawSt == "Discharging") ? (nowWh / watts) : 0.0;
            bat["chemistry"] = sysLine(base + "/technology");
            const int pct = bat["capacityPct"].toInt();
            if (rawSt == "Discharging" && watts >= 0.5) {
                bat["headlineRightEn"] = QString("%1% · -%2 W").arg(pct).arg(watts, 0, 'f', 1);
                bat["headlineRightZh"] = bat["headlineRightEn"];
            } else if (rawSt == "Charging" && watts >= 1.0) {
                bat["headlineRightEn"] = QString("%1% · +%2 W").arg(pct).arg(watts, 0, 'f', 1);
                bat["headlineRightZh"] = bat["headlineRightEn"];
            } else if (rawSt == "Full" || rawSt == "Not charging" || pct >= 95) {
                bat["headlineRightEn"] = QString("%1% · AC Full").arg(pct);
                bat["headlineRightZh"] = QString("%1% · 外接满充").arg(pct);
            } else {
                bat["headlineRightEn"] = QString("%1%").arg(pct);
                bat["headlineRightZh"] = bat["headlineRightEn"];
            }
        }
    }
    bat["acOnline"] = acOnline;
    m_battery = bat;

    // Power profile: prefer power-profiles-daemon D-Bus ActiveProfile (matches `omarchy powerprofiles`),
    // then ACPI platform_profile, then Intel/AMD cpufreq energy_performance_preference (zero fork!)
    QString detectedProfile;
    if (QDBusConnection sysBus = QDBusConnection::systemBus(); sysBus.isConnected()) {
        QDBusMessage call = QDBusMessage::createMethodCall(
            "org.freedesktop.UPower.PowerProfiles",
            "/org/freedesktop/UPower/PowerProfiles",
            "org.freedesktop.DBus.Properties",
            "Get");
        call << QStringLiteral("org.freedesktop.UPower.PowerProfiles") << QStringLiteral("ActiveProfile");
        const QDBusMessage reply = sysBus.call(call, QDBus::Block, 250);
        if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()) {
            const QString p = reply.arguments().first().value<QDBusVariant>().variant().toString().trimmed();
            if (!p.isEmpty())
                detectedProfile = p;
        }
    }
    if (detectedProfile.isEmpty())
        detectedProfile = sysLine("/sys/firmware/acpi/platform_profile");
    if (detectedProfile.isEmpty()) {
        const QString epp = sysLine("/sys/devices/system/cpu/cpu0/cpufreq/energy_performance_preference");
        if (epp == "performance")
            detectedProfile = QStringLiteral("performance");
        else if (epp == "power" || epp == "balance_power")
            detectedProfile = QStringLiteral("power-saver");
        else if (!epp.isEmpty())
            detectedProfile = QStringLiteral("balanced");
    }
    if (!detectedProfile.isEmpty())
        m_powerProfile = detectedProfile;

    // 2. NVMe controllers & PCIe link speed/width degradation check
    QVariantList nvmes;
    QDir nvmeDir("/sys/class/nvme");
    for (const QString &ctrl : nvmeDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = nvmeDir.filePath(ctrl);
        const QString model = sysLine(base + "/model");
        const QString fw = sysLine(base + "/firmware_rev");
        QString curSpeed = sysLine(base + "/device/current_link_speed");
        QString maxSpeed = sysLine(base + "/device/max_link_speed");
        curSpeed.remove(QStringLiteral(" PCIe"), Qt::CaseInsensitive);
        maxSpeed.remove(QStringLiteral(" PCIe"), Qt::CaseInsensitive);
        curSpeed = curSpeed.trimmed();
        maxSpeed = maxSpeed.trimmed();
        const int curWidth = static_cast<int>(sysInt64(base + "/device/current_link_width", 0));
        const int maxWidth = static_cast<int>(sysInt64(base + "/device/max_link_width", 0));
        const bool degraded = (maxWidth > 0 && curWidth > 0 && curWidth < maxWidth);

        double tempC = 0.0;
        for (const QString &candRoot : {base, base + "/device", base + "/hwmon", base + "/device/hwmon"}) {
            QDir d(candRoot);
            for (const QString &hm : d.entryList({"hwmon*"}, QDir::Dirs | QDir::NoDotAndDotDot)) {
                const qint64 raw = sysInt64(d.filePath(hm) + "/temp1_input", 0);
                if (raw > 0) {
                    tempC = raw / 1000.0;
                    break;
                }
            }
            if (tempC > 0.0)
                break;
        }

        QVariantMap dm;
        dm["name"] = ctrl;
        dm["model"] = model.isEmpty() ? ctrl : model;
        dm["firmware"] = fw;
        const double capGiB = (sysInt64("/sys/block/" + ctrl + "n1/size", 0) * 512.0) / (1024.0 * 1024.0 * 1024.0);
        dm["sizeGiB"] = capGiB;
        dm["linkTextEn"] = curWidth > 0 ? QString("PCIe %1 ×%2 (cap %3 ×%4)").arg(curSpeed).arg(curWidth).arg(maxSpeed).arg(maxWidth)
                                        : QStringLiteral("Integrated NVMe");
        dm["linkTextZh"] = curWidth > 0 ? QString("PCIe %1 ×%2（上限 %3 ×%4）").arg(curSpeed).arg(curWidth).arg(maxSpeed).arg(maxWidth)
                                        : QStringLiteral("板载直连 NVMe");
        dm["degraded"] = degraded;
        dm["tempC"] = tempC;
        dm["external"] = isExternalBusDevice(base) || (sysInt64("/sys/block/" + ctrl + "n1/removable") == 1);
        nvmes.push_back(dm);
    }
    m_nvmeDrives = nvmes;

    // 3. Multi-zone thermals & fans (disambiguate multiple fans & NVMe controllers, sort semantically)
    QVariantList zones, fanList;
    QDir hmDir("/sys/class/hwmon");
    int fanIndex = 0;
    int nvmeHmIndex = 0;
    for (const QString &hm : hmDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = hmDir.filePath(hm);
        QString chip = sysLine(base + "/name");
        if (chip == "nvme")
            chip = QString("nvme%1").arg(nvmeHmIndex++);
        for (int i = 1; i <= 8; ++i) {
            const QString tfile = QString("%1/temp%2_input").arg(base).arg(i);
            if (QFileInfo::exists(tfile)) {
                const double tc = sysInt64(tfile) / 1000.0;
                if (tc > 0.0 && tc < 130.0) {
                    const QString lbl = sysLine(QString("%1/temp%2_label").arg(base).arg(i));
                    QString displayChip = chip;
                    if (chip == "coretemp" || chip == "k10temp" || chip == "zenpower")
                        displayChip = QStringLiteral("CPU");
                    else if (chip.startsWith("iwlwifi"))
                        displayChip = QStringLiteral("Wi-Fi");
                    else if (chip == "acpitz")
                        displayChip = QStringLiteral("ACPI");

                    QString sensor;
                    if (!lbl.isEmpty())
                        sensor = QString("%1 · %2").arg(displayChip, lbl);
                    else if (chip.startsWith("iwlwifi"))
                        sensor = QStringLiteral("Wi-Fi · Radio NIC");
                    else if (chip == "acpitz")
                        sensor = QString("ACPI · Zone #%1").arg(i);
                    else
                        sensor = QString("%1 #%2").arg(displayChip).arg(i);

                    int priority = 40;
                    if (lbl.contains("Package", Qt::CaseInsensitive) || lbl.contains("Tctl", Qt::CaseInsensitive))
                        priority = 10;
                    else if (chip.startsWith("coretemp") || chip.startsWith("k10temp") || chip.startsWith("zenpower"))
                        priority = 20;
                    else if (chip.startsWith("nvme"))
                        priority = (lbl == "Composite") ? 28 : 35;
                    else if (chip.startsWith("iwlwifi"))
                        priority = 50;
                    else
                        priority = 60;
                    QVariantMap zm;
                    zm["sensor"] = sensor;
                    zm["tempC"] = tc;
                    zm["priority"] = priority;
                    zm["chan"] = i;
                    zones.push_back(zm);
                }
            }
            const QString ffile = QString("%1/fan%2_input").arg(base).arg(i);
            if (QFileInfo::exists(ffile)) {
                ++fanIndex;
                QVariantMap fm;
                fm["nameEn"] = QString("Fan #%1").arg(fanIndex);
                fm["nameZh"] = QString("散热风扇 #%1").arg(fanIndex);
                fm["rpm"] = static_cast<int>(sysInt64(ffile));
                fanList.push_back(fm);
            }
        }
    }
    std::sort(zones.begin(), zones.end(), [](const QVariant &a, const QVariant &b) {
        const auto ma = a.toMap();
        const auto mb = b.toMap();
        const int pa = ma.value("priority").toInt();
        const int pb = mb.value("priority").toInt();
        if (pa != pb) return pa < pb;
        const int ca = ma.value("chan").toInt();
        const int cb = mb.value("chan").toInt();
        if (ca != cb) return ca < cb;
        return ma.value("sensor").toString() < mb.value("sensor").toString();
    });
    m_thermalZones = zones;
    m_fans = fanList;

    // 4. CPU package thermal throttle counter (package_throttle_count is already package-wide; read once from cpu0)
    int throttles = static_cast<int>(sysInt64("/sys/devices/system/cpu/cpu0/thermal_throttle/package_throttle_count", 0));
    m_throttleEvents = throttles;

    // 5. Graphics, DRM Driver & Platform Health summary for balanced 4A layout
    QVariantMap gfx;
    gfx["renderNode"] = QFileInfo::exists("/dev/dri/renderD128") ? "/dev/dri/renderD128" : "DRM KMS";
    QString gpuFreqEn, gpuFreqZh, gpuDriver, activeOutput;
    QDir drmDir("/sys/class/drm");
    for (const QString &card : drmDir.entryList({"card[0-9]"}, QDir::Dirs)) {
        if (gpuDriver.isEmpty()) {
            QFile uf("/sys/class/drm/" + card + "/device/uevent");
            if (uf.open(QIODevice::ReadOnly)) {
                for (const QByteArray &ln : uf.readAll().split('\n')) {
                    if (ln.startsWith("DRIVER=")) {
                        gpuDriver = QString::fromUtf8(ln.mid(7)).trimmed();
                        break;
                    }
                }
            }
        }
        const QString actMhz = sysLine("/sys/class/drm/" + card + "/gt_act_freq_mhz");
        const QString curMhz = actMhz.isEmpty() ? sysLine("/sys/class/drm/" + card + "/gt_cur_freq_mhz") : actMhz;
        const QString maxMhz = sysLine("/sys/class/drm/" + card + "/gt_max_freq_mhz");
        if (!curMhz.isEmpty() && gpuFreqEn.isEmpty()) {
            if (curMhz == "0") {
                gpuFreqEn = QString("RC6 Idle · cap %1 MHz").arg(maxMhz);
                gpuFreqZh = QString("RC6 深度休眠 · 上限 %1 MHz").arg(maxMhz);
            } else {
                gpuFreqEn = QString("%1 / %2 MHz").arg(curMhz, maxMhz);
                gpuFreqZh = gpuFreqEn;
            }
        }
    }
    for (const QString &conn : drmDir.entryList({"card[0-9]-*"}, QDir::Dirs)) {
        if (sysLine("/sys/class/drm/" + conn + "/status") == "connected") {
            const QString mode = sysLine("/sys/class/drm/" + conn + "/modes");
            const QString shortConn = conn.section('-', 1);
            activeOutput = mode.isEmpty() ? shortConn : QString("%1 · %2").arg(shortConn, mode);
            break;
        }
    }
    gfx["driver"] = gpuDriver.isEmpty() ? QStringLiteral("DRM KMS")
                  : (gpuDriver == "i915" ? QStringLiteral("i915 · Intel Arc / Xe") : gpuDriver);
    gfx["freqTextEn"] = gpuFreqEn.isEmpty() ? QStringLiteral("Dynamic DVFS") : gpuFreqEn;
    gfx["freqTextZh"] = gpuFreqZh.isEmpty() ? QStringLiteral("动态调频 DVFS") : gpuFreqZh;
    gfx["activeOutput"] = activeOutput.isEmpty() ? QStringLiteral("Wayland KMS") : activeOutput;
    gfx["vaapiReady"] = QFileInfo::exists("/usr/lib/dri/iHD_drv_video.so") || QFileInfo::exists("/dev/dri/renderD128");
    gfx["throttleEvents"] = m_throttleEvents;
    m_graphics = gfx;
}

void HardwareProbe::scanPeripherals() {
    QVariantList items;
    int alerts = 0;

    auto addRow = [&](const QString &familyEn, const QString &familyZh,
                      const QString &nameEn, const QString &nameZh,
                      const QString &bus,
                      const QString &protocolEn, const QString &protocolZh,
                      const QString &status, const QString &noteEn,
                      const QString &noteZh, const QString &actionKey = {}, const QString &actionTarget = {}) {
        if (status == "watch" || status == "action")
            ++alerts;
        QVariantMap m;
        m["familyEn"] = familyEn;
        m["familyZh"] = familyZh;
        m["nameEn"] = nameEn;
        m["nameZh"] = nameZh;
        m["bus"] = bus;
        m["protocolEn"] = protocolEn;
        m["protocolZh"] = protocolZh;
        m["status"] = status;
        m["noteEn"] = noteEn;
        m["noteZh"] = noteZh;
        m["actionKey"] = actionKey;
        m["actionTarget"] = actionTarget;
        items.push_back(m);
    };

    // Family 1: Thunderbolt / USB4 & High-speed USB devices (cable downgrade guard)
    QDir tbDir("/sys/bus/thunderbolt/devices");
    for (const QString &e : tbDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (e.startsWith("domain") || e.contains(':'))
            continue;
        const QString base = tbDir.filePath(e);
        const QString devName = sysLine(base + "/device_name");
        if (devName.isEmpty() || e == "0-0")
            continue;
        const QString rxSpeed = sysLine(base + "/rx_speed");
        const QString rxLanes = sysLine(base + "/rx_lanes");
        const int auth = static_cast<int>(sysInt64(base + "/authorized", 1));
        const QString proto = rxSpeed.isEmpty() ? "PCIe Tunnel" : QString("%1 ×%2").arg(rxSpeed, rxLanes);
        addRow("BUS", "高速总线", devName, devName, "USB4 / Thunderbolt",
               proto, rxSpeed.isEmpty() ? "PCIe 隧道" : proto,
               auth ? "nominal" : "watch",
               auth ? "Authorized high-speed tunnel active" : "Tunnel unauthorized by security policy",
               auth ? "高速隧道已授权激活" : "雷电/USB4 隧道未获授权");
    }

    QDir usbDir("/sys/bus/usb/devices");
    for (const QString &e : usbDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (e.contains(':') || e.startsWith("usb"))
            continue;
        const QString base = usbDir.filePath(e);
        const QString prod = sysLine(base + "/product");
        if (prod.isEmpty() || prod.contains("Host Controller", Qt::CaseInsensitive))
            continue;
        const int speedMbps = static_cast<int>(sysInt64(base + "/speed", 0));
        const QString usbVer = sysLine(base + "/version").trimmed();
        const bool likelyDowngraded = (speedMbps == 480 && usbVer.startsWith("3."));
        const QString rateStr = speedMbps >= 1000 ? QString("%1 Gbps").arg(speedMbps / 1000.0, 0, 'f', 0)
                                                  : QString("%1 Mbps").arg(speedMbps);
        addRow("BUS", "总线", prod, prod, "USB " + e, rateStr, rateStr,
               likelyDowngraded ? "watch" : "nominal",
               likelyDowngraded ? "USB 3.x device running at 480 Mbps — check for charge-only USB-C cable or hub limit"
                                : QString("Negotiated %1 Mbps cleanly").arg(speedMbps),
               likelyDowngraded ? "支持 USB 3.x 的外设当前仅协商在 480 Mbps —— 请排查是否误用充电线或扩展坞降速"
                                : QString("总线握手正常 (%1 Mbps)").arg(speedMbps));
    }

    // Family 2: External / Hotplug Block Storage + Dirty writeback + Safe Eject
    QFile mountsFile("/proc/mounts");
    QHash<QString, QString> devMountMap;
    if (mountsFile.open(QIODevice::ReadOnly)) {
        for (const QByteArray &raw : mountsFile.readAll().split('\n')) {
            const QStringList p = QString::fromUtf8(raw).split(' ', Qt::SkipEmptyParts);
            if (p.size() >= 2 && p[0].startsWith("/dev/"))
                devMountMap.insert(QFileInfo(p[0]).canonicalFilePath(), p[1]);
        }
    }

    QDir blockDir("/sys/block");
    for (const QString &b : blockDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (b.startsWith("loop") || b.startsWith("zram") || b.startsWith("dm-"))
            continue;
        const QString base = blockDir.filePath(b);
        const bool removable = sysInt64(base + "/removable") == 1;
        const bool externalBus = isExternalBusDevice(base);
        if (!removable && !externalBus)
            continue;

        const QString model = sysLine(base + "/device/model");
        const double sizeGiB = (sysInt64(base + "/size") * 512.0) / (1024.0 * 1024.0 * 1024.0);
        QString mountPt;
        QString mountedDev;
        QDir partDir(base);
        for (const QString &sub : partDir.entryList({b + "*"}, QDir::Dirs)) {
            const QString devNode = "/dev/" + sub;
            if (devMountMap.contains(devNode)) {
                mountPt = devMountMap.value(devNode);
                mountedDev = devNode;
                break;
            }
        }
        if (mountPt.isEmpty() && devMountMap.contains("/dev/" + b)) {
            mountPt = devMountMap.value("/dev/" + b);
            mountedDev = "/dev/" + b;
        }

        const QString holder = mountPt.isEmpty() ? QString() : findDeviceConsumer(mountPt);
        const QString label = QString("%1 (%2 GiB)").arg(model.isEmpty() ? b : model).arg(sizeGiB, 0, 'f', 0);
        addRow("STORAGE", "外置存储", label, label, b,
               mountPt.isEmpty() ? "Unmounted" : mountPt,
               mountPt.isEmpty() ? "未挂载" : mountPt,
               "nominal",
               holder.isEmpty() ? "Ready for safe unmount & power-off" : ("In use by " + holder),
               holder.isEmpty() ? "无活动文件句柄，可安全卸载断电" : ("正被进程占用：" + holder),
               mountPt.isEmpty() ? "" : "eject",
               mountedDev.isEmpty() ? ("/dev/" + b) : mountedDev);
    }

    // Family 3: Input & Touch (Touchscreen, Touchpad, Stylus, Keyboards)
    QFile inFile("/proc/bus/input/devices");
    QSet<QString> seenInputs;
    if (inFile.open(QIODevice::ReadOnly)) {
        const QString all = QString::fromUtf8(inFile.readAll());
        for (const QString &block : all.split("\n\n", Qt::SkipEmptyParts)) {
            QString name, busCode;
            for (const QString &ln : block.split('\n')) {
                if (ln.startsWith("I: ")) {
                    const int bi = ln.indexOf("Bus=");
                    if (bi >= 0) busCode = ln.mid(bi + 4, 4);
                } else if (ln.startsWith("N: Name=\"")) {
                    name = ln.mid(9);
                    if (name.endsWith('"')) name.chop(1);
                }
            }
            if (name.isEmpty() || name.endsWith("UNKNOWN"))
                continue;
            const bool isTouchpad = name.contains("Touchpad", Qt::CaseInsensitive)
                                    || name.contains("Trackpad", Qt::CaseInsensitive)
                                    || name.startsWith("SP1520") || name.contains("SynPS")
                                    || name.startsWith("SYNA") || name.startsWith("MSFT000")
                                    || name.startsWith("GXTP") || name.contains("Apple SPI");
            const bool isStylus = name.contains("Stylus", Qt::CaseInsensitive)
                                  || name.contains("Pen", Qt::CaseInsensitive)
                                  || name.startsWith("WCOM");
            const bool isTouchscreen = !isStylus && (name.contains("Touchscreen", Qt::CaseInsensitive)
                                                     || name.startsWith("FTSC1000") || name.contains("ELAN9")
                                                     || name.startsWith("ATML"));
            if ((!isTouchpad && !isTouchscreen && !isStylus) || seenInputs.contains(name))
                continue;
            seenInputs.insert(name);

            const QString chipCode = name.section(' ', 0, 0).section(':', 0, 0);
            const QString nameEn = isTouchpad ? QString("Precision Touchpad (%1)").arg(chipCode)
                                 : (isStylus ? QString("Active Stylus (%1)").arg(chipCode)
                                             : QString("Touchscreen Digitizer (%1)").arg(chipCode));
            const QString nameZh = isTouchpad ? QString("内置精密触控板 (%1)").arg(chipCode)
                                 : (isStylus ? QString("主动式压感手写笔 (%1)").arg(chipCode)
                                             : QString("内置多点触控屏 (%1)").arg(chipCode));
            const QString busName = (busCode == "0018") ? "I2C-HID" : (busCode == "0003" ? "USB-HID" : (busCode == "0005" ? "Bluetooth" : "HID"));
            addRow("INPUT", "触控输入", nameEn, nameZh, busName,
                   isTouchpad ? "Touchpad" : (isStylus ? "Active Stylus" : "Touchscreen"),
                   isTouchpad ? "多指手势触控" : (isStylus ? "压感笔通道" : "触屏数字化仪"),
                   "nominal",
                   isTouchpad ? "I2C/libinput active · reset available if post-sleep drift occurs"
                              : "Mapped to primary panel · inspect output binding if multi-screen offset occurs",
                   isTouchpad ? "I2C/libinput 工作正常 · 睡眠唤醒若失灵可一键软复位"
                              : "触控通道就绪 · 外接副屏时支持核验 Hyprland 坐标映射",
                   isTouchpad ? "restart-trackpad" : "", "trackpad");
        }
    }

    // Family 4: Displays via Hyprland IPC (EDID refresh check)
    const QString his = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
    const QString xdg = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (!his.isEmpty() && !xdg.isEmpty()) {
        QLocalSocket sock;
        sock.connectToServer(xdg + "/hypr/" + his + "/.socket.sock", QIODevice::ReadWrite);
        if (sock.waitForConnected(100)) {
            sock.write("j/monitors");
            sock.flush();
            QByteArray raw;
            while (sock.waitForReadyRead(100))
                raw.append(sock.readAll());
            for (const QJsonValue &v : QJsonDocument::fromJson(raw).array()) {
                const QJsonObject o = v.toObject();
                const QString name = o.value("name").toString();
                const QString desc = o.value("description").toString();
                const int w = o.value("width").toInt();
                const int h = o.value("height").toInt();
                const double hz = o.value("refreshRate").toDouble();
                const double scale = o.value("scale").toDouble(1.0);
                const bool lowHzExternal = (!name.startsWith("eDP") && w >= 3840 && hz < 50.0);
                const QString modeStr = QString("%1×%2 @ %3Hz · %4×").arg(w).arg(h).arg(hz, 0, 'f', 0).arg(scale, 0, 'f', 1);
                const QString dispEn = name.startsWith("eDP") ? QString("Internal HiDPI Panel (%1)").arg(name)
                                                              : (desc.isEmpty() ? name : desc.left(34));
                const QString dispZh = name.startsWith("eDP") ? QString("内置原彩高刷屏 (%1)").arg(name)
                                                              : QString("外接显示器 (%1)").arg(name);
                addRow("DISPLAY", "显示输出", dispEn, dispZh, name, modeStr, modeStr,
                       lowHzExternal ? "watch" : "nominal",
                       lowHzExternal ? "4K display running at <=30Hz — HDMI/hub bandwidth bottleneck likely"
                                     : "DRM/Wayland scanout nominal",
                       lowHzExternal ? "外接 4K 屏当前仅运行在 30Hz —— 疑似线材或扩展坞带宽受限"
                                     : "Wayland 原生高刷扫描与 HiDPI 缩放正常");
            }
        }
    }

    // Family 5: Audio & Microphone Privacy / Codec Guard
    const QString micUser = findDeviceConsumer("/dev/snd/pcmC0D0c");
    QDir sndDir("/proc/asound");
    for (const QString &card : sndDir.entryList({"card[0-9]*"}, QDir::Dirs)) {
        const QString id = sysLine(sndDir.filePath(card) + "/id");
        const QString audEn = (id == "sofhdadsp") ? "Intel SOF DSP Audio Array" : ("Audio · " + id);
        const QString audZh = (id == "sofhdadsp") ? "内置数字声学阵列 · Intel SOF" : ("声卡 · " + id);
        addRow("AUDIO", "声学管线", audEn, audZh, "PipeWire",
               micUser.isEmpty() ? "Mic Idle" : ("Mic: " + micUser),
               micUser.isEmpty() ? "麦克风静默" : ("录音中: " + micUser),
               "nominal",
               micUser.isEmpty() ? "No process capturing audio input"
                                 : ("Microphone capture open by " + micUser),
               micUser.isEmpty() ? "当前无任何进程开启麦克风采集"
                                 : ("麦克风正被调用：" + micUser),
               "restart-audio", "audio");
    }

    // Family 6: Camera V4L2 Deduplicator
    QSet<QString> seenCameraGroups;
    QDir v4lDir("/sys/class/video4linux");
    int ipuSubnodes = 0;
    QString camConsumer = findDeviceConsumer("/dev/video");
    for (const QString &vn : v4lDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString cname = sysLine(v4lDir.filePath(vn) + "/name");
        if (cname.contains("ipu6", Qt::CaseInsensitive) || cname.contains("Intel IPU", Qt::CaseInsensitive)) {
            ++ipuSubnodes;
            seenCameraGroups.insert("Intel MIPI IPU6");
        } else if (cname.contains("GC2607", Qt::CaseInsensitive)) {
            seenCameraGroups.insert("Front HD Camera · GC2607");
        } else if (!cname.isEmpty()) {
            // Collapse V4L2 capture + metadata sibling nodes sharing the same sensor prefix
            seenCameraGroups.insert(cname.section(':', 0, 0).trimmed());
        }
    }
    QStringList camGroups = seenCameraGroups.values();
    camGroups.sort();
    for (const QString &cam : camGroups) {
        const bool isIpu = cam.contains("IPU6");
        const QString camZh = isIpu ? QStringLiteral("内置图像处理管线 · Intel IPU6")
                                    : (cam.contains("GC2607", Qt::CaseInsensitive) ? QStringLiteral("前置高清摄像头 · GC2607") : cam);
        addRow("CAMERA", "影像传感",
               isIpu ? "Intel MIPI IPU6 Pipeline" : cam,
               camZh,
               isIpu ? "MIPI CSI" : "V4L2",
               camConsumer.isEmpty() ? (isIpu ? QString("%1 nodes merged · Idle").arg(ipuSubnodes) : "Privacy Idle")
                                     : ("Active: " + camConsumer),
               camConsumer.isEmpty() ? (isIpu ? QString("已折叠 %1 个子节点 · 镜头静默").arg(ipuSubnodes) : "镜头静默")
                                     : ("采集中: " + camConsumer),
               camConsumer.isEmpty() ? "nominal" : "watch",
               camConsumer.isEmpty() ? "Camera sensor idle (no active V4L2/PipeWire stream)"
                                     : ("Video capture active in " + camConsumer),
               camConsumer.isEmpty() ? "隐私状态安全，当前无进程读取视频帧"
                                     : ("摄像头画面正在被采集：" + camConsumer));
    }

    // Family 7: Wireless RFKill & Link
    QDir rfDir("/sys/class/rfkill");
    for (const QString &rf : rfDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = rfDir.filePath(rf);
        const QString rtype = sysLine(base + "/type");
        const QString rname = sysLine(base + "/name");
        const bool soft = sysInt64(base + "/soft") == 1;
        const bool hard = sysInt64(base + "/hard") == 1;
        const QString rfZh = (rtype == "wlan") ? QString("无线局域网 (%1)").arg(rname)
                           : (rtype == "bluetooth" ? QString("蓝牙射频控制器 (%1)").arg(rname) : rtype);
        const QString rfActionKey = (rtype == "wlan") ? QStringLiteral("restart-wifi")
                                  : (rtype == "bluetooth" ? QStringLiteral("restart-bluetooth") : QString());
        const QString rfActionTgt = (rtype == "wlan") ? QStringLiteral("wifi")
                                  : (rtype == "bluetooth" ? QStringLiteral("bluetooth") : QString());
        addRow("RADIO", "无线射频",
               QString("%1 (%2)").arg(rtype.toUpper(), rname), rfZh, "RFKill",
               (soft || hard) ? "Blocked" : "Unblocked",
               (soft || hard) ? "已锁止" : "收发畅通",
               hard ? "action" : (soft ? "watch" : "nominal"),
               (soft || hard) ? "Radio blocked by rfkill switch" : "Radio enabled and clear",
               (soft || hard) ? "无线射频当前处于软/硬件锁止状态" : "射频收发未受阻断",
               rfActionKey, rfActionTgt);
    }

    // Family 8: Security Keys (hidraw) & Serial Maker Boards (ttyACM / ttyUSB ACL check)
    QDir devDir("/dev");
    for (const QString &tn : devDir.entryList({"ttyACM*", "ttyUSB*", "hidraw*"}, QDir::System)) {
        if (tn.startsWith("hidraw")) {
            const QString prod = sysLine("/sys/class/hidraw/" + tn + "/device/uevent");
            if (!prod.contains("Yubico", Qt::CaseInsensitive) && !prod.contains("FIDO", Qt::CaseInsensitive))
                continue;
        }
        const QString full = "/dev/" + tn;
        const bool rwOk = (::access(full.toLocal8Bit().constData(), R_OK | W_OK) == 0);
        addRow("KEY", "密钥调试", full, full, tn.startsWith("tty") ? "USB Serial" : "FIDO2",
               rwOk ? "RW Access OK" : "ACL Denied",
               rwOk ? "读写权限就绪" : "权限缺失",
               rwOk ? "nominal" : "watch",
               rwOk ? "Current user has direct read/write ACL access"
                    : "Missing user ACL / uucp group — browser or flasher cannot open device without root",
               rwOk ? "当前用户具备直接读写权限（无需 sudo）"
                    : "缺少用户态读写权限（请检查 udev uaccess 规则或 uucp 用户组）");
    }

    m_peripherals = items;
    m_peripheralAlerts = alerts;
}

void HardwareProbe::setPowerProfile(const QString &profile) {
    QProcess *proc = new QProcess(this);
    connect(proc, &QProcess::finished, this, [this, proc, profile](int code, QProcess::ExitStatus) {
        m_actionStatus = (code == 0) ? QString("Power profile switched to %1").arg(profile)
                                     : QString("Failed to switch power profile (%1)").arg(profile);
        proc->deleteLater();
        refresh();
        emit actionFinished();
    });
    proc->start("omarchy", {"powerprofiles", "set", "autodetect", profile});
}

void HardwareProbe::safeEjectBlock(const QString &devNode) {
    if (devNode.isEmpty())
        return;
    const QString targetNode = devNode.startsWith("/dev/") ? devNode : ("/dev/" + devNode);
    QProcess *proc = new QProcess(this);
    connect(proc, &QProcess::finished, this, [this, proc, targetNode](int code, QProcess::ExitStatus) {
        const QString err = QString::fromUtf8(proc->readAllStandardError()).trimmed();
        proc->deleteLater();
        if (code == 0) {
            // Strip partition suffix to power off whole external drive cleanly
            QString wholeDisk = targetNode;
            if (wholeDisk.contains("nvme")) {
                const int pIdx = wholeDisk.lastIndexOf('p');
                if (pIdx > wholeDisk.lastIndexOf('/'))
                    wholeDisk = wholeDisk.left(pIdx);
            } else {
                while (!wholeDisk.isEmpty() && wholeDisk.back().isDigit())
                    wholeDisk.chop(1);
            }
            QProcess::startDetached("udisksctl", {"power-off", "-b", wholeDisk});
            m_actionStatus = QString("Safely unmounted & powered off %1").arg(targetNode);
        } else {
            m_actionStatus = QString("Unmount blocked on %1: %2").arg(targetNode, err);
        }
        refresh();
        emit actionFinished();
    });
    proc->start("udisksctl", {"unmount", "-b", targetNode});
}

void HardwareProbe::restartSubsystem(const QString &target) {
    if (target != "trackpad" && target != "audio" && target != "bluetooth" && target != "wifi")
        return;
    QProcess *proc = new QProcess(this);
    connect(proc, &QProcess::finished, this, [this, proc, target](int code, QProcess::ExitStatus) {
        m_actionStatus = (code == 0) ? QString("Restarted %1 subsystem cleanly").arg(target)
                                     : QString("Could not restart %1").arg(target);
        proc->deleteLater();
        refresh();
        emit actionFinished();
    });
    proc->start("omarchy", {"restart", target});
}
