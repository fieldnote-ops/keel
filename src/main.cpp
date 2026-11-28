// keel — Zero-tax system steward, entity locator, profiler & hardware fieldbook for Omarchy.

#include "backend.h"
#include "fast_cli.h"
#include "theme.h"
#include "translator.h"
#include "visuals/flame_graph_item.h"
#include "visuals/signal_field_item.h"

#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <algorithm>

#ifndef KEEL_VERSION
#define KEEL_VERSION "0.1.1"
#endif

int main(int argc, char *argv[]) {
    // Ultra-fast <3ms pure-C++ CLI fast-path BEFORE initializing Wayland / OpenGL / QtGui
    GuiLaunchOptions guiOpts;
    const int cliCode = tryRunFastCli(argc, argv, guiOpts);
    if (cliCode >= 0)
        return cliCode;

    // Avoid Qt6 RHI offscreen abort when omarchy-agent-look-app probes QT_QUICK_BACKEND=rhi under QT_QPA_PLATFORM=offscreen
    if (qEnvironmentVariable("QT_QPA_PLATFORM") == "offscreen"
        && qEnvironmentVariable("QT_QUICK_BACKEND") == "rhi") {
        qputenv("QT_QUICK_BACKEND", "software");
    }

    QGuiApplication app(argc, argv);
    app.setApplicationName("keel");
    app.setApplicationVersion(KEEL_VERSION);
    app.setDesktopFileName("keel");
    app.setWindowIcon(QIcon::fromTheme("keel", QIcon(":/keel.svg")));

    QQuickStyle::setStyle("Material");

    qmlRegisterType<SignalFieldItem>("Keel.Visuals", 1, 0, "SignalFieldItem");
    qmlRegisterType<FlameGraphItem>("Keel.Visuals", 1, 0, "FlameGraphItem");

    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend(guiOpts.initialPage, QString::fromUtf8(guiOpts.initialQuery));

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/qml/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // Plain-text window geometry persistence (~/.local/state/keel/ui.ini) during normal interactive runs
    const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT");
    if (shot.isEmpty()) {
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst())) {
            const QString stateDir = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + "/keel";
            const QString iniPath = stateDir + "/ui.ini";
            QSettings uiState(iniPath, QSettings::IniFormat);
            const int savedW = uiState.value("window/width", 0).toInt();
            const int savedH = uiState.value("window/height", 0).toInt();
            if (savedW >= 520 && savedW <= 3840 && savedH >= 420 && savedH <= 2160)
                window->resize(savedW, savedH);
            QObject::connect(&app, &QCoreApplication::aboutToQuit, window, [window, stateDir, iniPath]() {
                QDir().mkpath(stateDir);
                QSettings out(iniPath, QSettings::IniFormat);
                out.setValue("window/width", std::clamp(window->width(), 520, 3840));
                out.setValue("window/height", std::clamp(window->height(), 420, 2160));
                out.sync();
            });
        }
    }

    // Official Omarchy offscreen inspection hook (`omarchy agent look app -- ./keel`)
    if (!shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst())) {
            if (size.size() == 2)
                window->resize(size[0].toInt(), size[1].toInt());
            else
                window->resize(1240, 820);
        }
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(650 + i * 280, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS")
                              ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS")
                              : 1400;
        QTimer::singleShot(650 + keys.size() * 280 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
