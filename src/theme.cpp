// Theme watching follows Omacut / Omarchy App Templates (MIT, David Heinemeier Hansson),
// extended with semantic surface tokens and shell.toml font base-size awareness.
#include "theme.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

namespace {

const QHash<QString, QColor> &fallbackColors() {
    static const QHash<QString, QColor> colors{
        {"accent", QColor("#7aa2f7")},     {"background", QColor("#161821")}, {"foreground", QColor("#e4e7f2")},
        {"selection", QColor("#293048")},  {"muted", QColor("#79829d")},      {"red", QColor("#f7768e")},
        {"green", QColor("#9ece6a")},      {"yellow", QColor("#e0af68")},     {"orange", QColor("#ff9e64")},
        {"blue", QColor("#7aa2f7")},       {"magenta", QColor("#bb9af7")},    {"cyan", QColor("#7dcfff")},
    };
    return colors;
}

const QList<QStringList> &aliases() {
    static const QList<QStringList> list{
        {"background", "bg", "color0"},
        {"foreground", "fg", "color7"},
        {"red", "color1"},
        {"green", "color2"},
        {"yellow", "color3"},
        {"blue", "color4"},
        {"magenta", "color5", "purple"},
        {"cyan", "color6"},
        {"muted", "color8", "dark_foreground"},
        {"selection", "selection_background", "color8", "background"},
        {"orange", "yellow"},
    };
    return list;
}

double luminance(const QColor &c) {
    auto linear = [](double v) { return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); };
    return .2126 * linear(c.redF()) + .7152 * linear(c.greenF()) + .0722 * linear(c.blueF());
}

QColor blend(const QColor &a, const QColor &b, double t) {
    return QColor::fromRgbF(
        std::clamp(a.redF() + (b.redF() - a.redF()) * t, 0.0, 1.0),
        std::clamp(a.greenF() + (b.greenF() - a.greenF()) * t, 0.0, 1.0),
        std::clamp(a.blueF() + (b.blueF() - a.blueF()) * t, 0.0, 1.0));
}

int parseBaseSizeFile(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return -1;
    bool inFont = false;
    static const QRegularExpression secRe(R"re(^\s*\[([^\]]+)\]\s*$)re");
    static const QRegularExpression kvRe(R"re(^\s*base-size\s*=\s*([0-9]+))re");
    while (!file.atEnd()) {
        const QString line = QString::fromUtf8(file.readLine()).trimmed();
        if (const auto sm = secRe.match(line); sm.hasMatch()) {
            inFont = (sm.captured(1).trimmed() == "font");
            continue;
        }
        if (inFont) {
            if (const auto km = kvRe.match(line); km.hasMatch())
                return std::clamp(km.captured(1).toInt(), 10, 22);
        }
    }
    return -1;
}

} // namespace

Theme::Theme(const QString &directory, QObject *parent, const QString &hyprctl, const QString &hyprlandEvents)
    : QObject(parent),
      m_directory(directory.isEmpty() ? QDir::homePath() + "/.local/state/omarchy/current" : directory) {
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(80);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_debounce.start(); });
    connect(&m_debounce, &QTimer::timeout, this, &Theme::reload);

    const bool hyprland = directory.isEmpty() && !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE");
    m_hyprctl = !hyprctl.isEmpty() ? hyprctl : hyprland ? QStandardPaths::findExecutable("hyprctl") : QString();
    m_roundingTimeout.setSingleShot(true);
    m_roundingTimeout.setInterval(500);
    connect(&m_roundingTimeout, &QTimer::timeout, &m_roundingProcess, &QProcess::kill);
    connect(&m_roundingProcess, &QProcess::errorOccurred, this, [this] { m_roundingTimeout.stop(); });
    connect(&m_roundingProcess, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        m_roundingTimeout.stop();
        const auto value = QJsonDocument::fromJson(m_roundingProcess.readAllStandardOutput()).object().value("int");
        if (code == 0 && status == QProcess::NormalExit && value.isDouble() && value.toInt(-1) >= 0
            && value.toInt() != m_radius) {
            m_radius = value.toInt();
            emit changed();
        }
        if (m_roundingAgain) {
            m_roundingAgain = false;
            refreshRounding();
        }
    });

    const QString events = !hyprlandEvents.isEmpty() ? hyprlandEvents
                         : hyprland ? qEnvironmentVariable("XDG_RUNTIME_DIR") + "/hypr/"
                                          + qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE") + "/.socket2.sock"
                                    : QString();
    connect(&m_events, &QLocalSocket::readyRead, this, [this] {
        while (m_events.canReadLine())
            if (m_events.readLine().startsWith("configreloaded>>"))
                refreshRounding();
    });
    connect(&m_events, &QLocalSocket::connected, this, [this] {
        m_reconnect.setInterval(1000);
        refreshRounding();
    });
    m_reconnect.setSingleShot(true);
    m_reconnect.setInterval(1000);
    connect(&m_events, &QLocalSocket::disconnected, &m_reconnect, qOverload<>(&QTimer::start));
    connect(&m_events, &QLocalSocket::errorOccurred, &m_reconnect, qOverload<>(&QTimer::start));
    connect(&m_reconnect, &QTimer::timeout, this, [this, events] {
        m_reconnect.setInterval(std::min(m_reconnect.interval() * 2, 60000));
        m_events.abort();
        m_events.connectToServer(events, QIODevice::ReadOnly);
    });
    if (!events.isEmpty())
        m_events.connectToServer(events, QIODevice::ReadOnly);
    refreshRounding();
    reload();
}

Theme::~Theme() {
    m_events.disconnect();
    m_roundingProcess.disconnect();
    if (m_roundingProcess.state() != QProcess::NotRunning) {
        m_roundingProcess.kill();
        m_roundingProcess.waitForFinished(1000);
    }
}

void Theme::refreshRounding() {
    if (m_hyprctl.isEmpty())
        return;
    if (m_roundingProcess.state() != QProcess::NotRunning) {
        m_roundingAgain = true;
        return;
    }
    m_roundingProcess.start(m_hyprctl, {"-j", "getoption", "decoration:rounding"});
    m_roundingTimeout.start();
}

Theme::Palette Theme::readThemeColors(const QString &path) {
    Palette palette;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return palette;
    static const QRegularExpression entry(R"re(^\s*([a-z0-9_]+)\s*=\s*(["']?)(#[0-9a-fA-F]{6}|light|dark)\2\s*(#.*)?$)re");
    QHash<QString, QString> modes;
    while (!file.atEnd()) {
        const auto match = entry.match(QString::fromUtf8(file.readLine()).trimmed());
        if (!match.hasMatch())
            continue;
        const QString key = match.captured(1), value = match.captured(3);
        if (value.startsWith('#'))
            palette.colors.insert(key, QColor(value));
        else
            modes.insert(key, value);
    }
    for (const QStringList &names : aliases())
        for (const QString &name : names.mid(1))
            if (!palette.colors.contains(names.first()) && palette.colors.contains(name))
                palette.colors.insert(names.first(), palette.colors.value(name));

    QString mode = modes.value("mode", modes.value("theme_type"));
    if (mode.isEmpty() && QFileInfo::exists(QFileInfo(path).absolutePath() + "/light.mode"))
        mode = "light";
    if (mode.isEmpty() && palette.colors.contains("background")) {
        const QColor bg = palette.colors.value("background");
        mode = bg.red() + bg.green() + bg.blue() > 382 ? "light" : "dark";
    }
    palette.light = (mode == "light");
    return palette;
}

int Theme::readShellBaseSize(const QString &shellTomlPath, const QString &themeShellTomlPath) {
    if (int sz = parseBaseSizeFile(shellTomlPath); sz > 0)
        return sz + 1;
    if (int sz = parseBaseSizeFile(themeShellTomlPath); sz > 0)
        return sz + 1;
    return 13;
}

QColor Theme::color(const QString &key) const {
    if (const auto it = m_colors.constFind(key); it != m_colors.constEnd())
        return *it;
    return fallbackColors().value(key, fallbackColors().value("foreground"));
}

QColor Theme::surface() const {
    if (m_colors.contains("lighter_background"))
        return m_colors.value("lighter_background");
    return blend(background(), foreground(), m_light ? 0.045 : 0.055);
}

QColor Theme::surfaceRaised() const {
    return blend(background(), foreground(), m_light ? 0.085 : 0.095);
}

QColor Theme::border() const {
    return blend(background(), foreground(), m_light ? 0.16 : 0.16);
}

QColor Theme::muted() const {
    // Guarantee WCAG-readable secondary contrast even on themes whose color8 is near-black
    return blend(background(), foreground(), m_light ? 0.62 : 0.64);
}

QVariantMap Theme::colors() const {
    QVariantMap out;
    for (auto it = fallbackColors().begin(); it != fallbackColors().end(); ++it)
        out.insert(it.key(), it.value());
    for (auto it = m_colors.begin(); it != m_colors.end(); ++it)
        out.insert(it.key(), it.value());
    return out;
}

QColor Theme::accentForeground() const {
    return luminance(accent()) > .179 ? QColor("#11131a") : QColor("#f8f9fc");
}

void Theme::reload() {
    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);

    QString ancestor = m_directory;
    while (!QFileInfo::exists(ancestor) && ancestor != "/")
        ancestor = QFileInfo(ancestor).absolutePath();
    const QString userShellToml = QDir::homePath() + "/.config/omarchy/shell.toml";
    const QString themeShellToml = m_directory + "/theme/shell.toml";
    QStringList candidates{ancestor, QFileInfo(ancestor).absolutePath(), m_directory,
                           m_directory + "/theme", m_directory + "/theme/colors.toml",
                           userShellToml, themeShellToml};
    candidates.removeDuplicates();
    for (const auto &path : candidates)
        if (QFileInfo::exists(path))
            m_watcher.addPath(path);

    const Palette palette = readThemeColors(m_directory + "/theme/colors.toml");
    const bool light = palette.colors.isEmpty() ? false : palette.light;
    const int textSize = readShellBaseSize(userShellToml, themeShellToml);
    if (palette.colors != m_colors || light != m_light || textSize != m_textSize) {
        m_colors = palette.colors;
        m_light = light;
        m_textSize = textSize;
        emit changed();
    }
}
