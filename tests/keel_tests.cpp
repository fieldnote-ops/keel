#include "backend.h"
#include "fast_cli.h"
#include "theme.h"
#include "translator.h"
#include "visuals/flame_graph_item.h"
#include "visuals/signal_field_item.h"

#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

class KeelTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QQuickStyle::setStyle("Material");
        qmlRegisterType<SignalFieldItem>("Keel.Visuals", 1, 0, "SignalFieldItem");
        qmlRegisterType<FlameGraphItem>("Keel.Visuals", 1, 0, "FlameGraphItem");
    }

    void fastCliHandlesStatusAndWhoCleanly() {
        GuiLaunchOptions opts;
        char arg0[] = "keel";
        char arg1[] = "status";
        char arg2[] = "--bar-json";
        char *argv[] = {arg0, arg1, arg2};
        QElapsedTimer timer;
        timer.start();
        const int rc = tryRunFastCli(3, argv, opts);
        QCOMPARE(rc, 0);
        // ACPI EC battery SMBus read can take ~60ms on laptops; still far under GUI launch
        QVERIFY2(timer.elapsed() < 350, "Fast CLI should bypass GUI init");
    }

    void fastCliAgentMatrixAndSkillInstallWork() {
        QTemporaryDir fakeHome;
        const QByteArray prevHome = qgetenv("HOME");
        qputenv("HOME", fakeHome.path().toUtf8());

        auto runArgs = [](std::initializer_list<const char *> args) {
            GuiLaunchOptions opts;
            std::vector<std::string> buf;
            std::vector<char *> ptrs;
            for (const char *s : args)
                buf.emplace_back(s);
            for (auto &s : buf)
                ptrs.push_back(s.data());
            return tryRunFastCli(static_cast<int>(ptrs.size()), ptrs.data(), opts);
        };

        QCOMPARE(runArgs({"keel", "--version"}), 0);
        QCOMPARE(runArgs({"keel", "top", "--limit", "5", "--json"}), 0);
        QCOMPARE(runArgs({"keel", "silicon", "--json"}), 0);
        QCOMPARE(runArgs({"keel", "reclaim", "--dry-run", "--json"}), 0);
        QCOMPARE(runArgs({"keel", "skill", "install"}), 0);
        QVERIFY(QFileInfo::exists(fakeHome.path() + "/.agents/skills/keel/SKILL.md"));
        QCOMPARE(runArgs({"keel", "skill", "remove"}), 0);
        QVERIFY(!QFileInfo::exists(fakeHome.path() + "/.agents/skills/keel/SKILL.md"));

        qputenv("HOME", prevHome);
    }

    void themeParsesLightAndDarkPalettes() {
        QTemporaryDir dir;
        QDir().mkpath(dir.path() + "/theme");
        QFile f(dir.path() + "/theme/colors.toml");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("mode = \"light\"\nbackground = \"#f4efe6\"\nforeground = \"#1f2328\"\naccent = \"#2b6cb0\"\n");
        f.close();

        Theme t(dir.path());
        QVERIFY(t.light());
        QCOMPARE(t.background(), QColor("#f4efe6"));
        QCOMPARE(t.accent(), QColor("#2b6cb0"));
    }

    void bilingualCatalogsHaveExactKeyAndPlaceholderParity() {
        QFile enFile(":/i18n/en.json");
        QFile zhFile(":/i18n/zh-CN.json");
        QVERIFY(enFile.open(QIODevice::ReadOnly));
        QVERIFY(zhFile.open(QIODevice::ReadOnly));

        const QJsonObject enObj = QJsonDocument::fromJson(enFile.readAll()).object();
        const QJsonObject zhObj = QJsonDocument::fromJson(zhFile.readAll()).object();
        QVERIFY(enObj.size() >= 100);
        QCOMPARE(enObj.keys(), zhObj.keys());

        static const QRegularExpression phRe("%[1-9]");
        for (auto it = enObj.begin(); it != enObj.end(); ++it) {
            const QString k = it.key();
            const QString enVal = it.value().toString();
            const QString zhVal = zhObj.value(k).toString();
            QVERIFY2(!zhVal.isEmpty(), qPrintable("Empty zh-CN translation for: " + k));

            QSet<QString> enPh, zhPh;
            auto m1 = phRe.globalMatch(enVal);
            while (m1.hasNext()) enPh.insert(m1.next().captured(0));
            auto m2 = phRe.globalMatch(zhVal);
            while (m2.hasNext()) zhPh.insert(m2.next().captured(0));
            QCOMPARE(enPh, zhPh);
        }

        // Every literal qsTr("...") in QML resources must be registered in both catalogs
        static const QRegularExpression qsTrRe(QStringLiteral("qsTr\\(\\s*\"([^\"]+)\"\\s*\\)"));
        QDirIterator it(QStringLiteral(":/qml"), QStringList{QStringLiteral("*.qml")}, QDir::Files);
        int scannedFiles = 0;
        while (it.hasNext()) {
            QFile qmlFile(it.next());
            QVERIFY(qmlFile.open(QIODevice::ReadOnly));
            ++scannedFiles;
            const QString src = QString::fromUtf8(qmlFile.readAll());
            auto matches = qsTrRe.globalMatch(src);
            while (matches.hasNext()) {
                const QString key = matches.next().captured(1);
                QVERIFY2(enObj.contains(key), qPrintable("Missing en.json key: " + key));
                QVERIFY2(zhObj.contains(key), qPrintable("Missing zh-CN.json key: " + key));
            }
        }
        QVERIFY(scannedFiles >= 8);
    }

    void translatorSwitchesChineseAndEnglishLive() {
        QTemporaryDir dir;
        const QString langFile = dir.path() + "/language";
        {
            QFile f(langFile);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("en\n");
        }
        Translator tr(langFile);
        QCOMPARE(tr.language(), QStringLiteral("en"));
        QVERIFY(!tr.isChinese());

        tr.cycleLanguage();
        QCOMPARE(tr.language(), QStringLiteral("zh-CN"));
        QVERIFY(tr.isChinese());
        QCOMPARE(tr.translate(nullptr, "1 · Pulse"), QStringLiteral("1 · 脉象"));
    }

    void traceEngineBuildsFlameGraphFromFoldedStacks() {
        SysProbe sys;
        TraceEngine trace(&sys);
        trace.loadFoldedText("P-Core;cargo;rustc;llvm_compile 40\nP-Core;cargo;ld 10\nE-Core;quickshell;render 10\n");
        QCOMPARE(trace.totalSamples(), 60);
        QVERIFY(trace.frameCount() >= 6);
        QVERIFY(!trace.topFunctions().isEmpty());

        // Verify FlameGraphItem zoom breadcrumb trail
        FlameGraphItem fg;
        fg.setEngine(&trace);
        for (const FlameFrame &f : trace.frames()) {
            if (f.name == "rustc") {
                fg.zoomToFrame(f.x0, f.w, f.depth);
                break;
            }
        }
        QVERIFY(fg.zoomed());
        const QVariantList crumbs = fg.zoomBreadcrumb();
        QVERIFY(crumbs.size() >= 3);
        QCOMPARE(crumbs.last().toMap().value("name").toString(), QStringLiteral("rustc"));

        // Verify laptop suspend-drift detection on systemd-analyze boot waterfall
        bool drift = false;
        const QVariantList boot = TraceEngine::parseBootTimeOutput(
            "Startup finished in 5.111s (firmware) + 2.448s (loader) + 58min 30.240s (kernel) + 7.247s (userspace) = 58min 45.046s",
            &drift);
        QVERIFY(drift);
        QCOMPARE(boot.size(), 4);
        double ratioSum = 0.0;
        for (const QVariant &v : boot) {
            const QVariantMap m = v.toMap();
            if (m.value("stage").toString() == "kernel")
                QVERIFY(m.value("drifted").toBool());
            else
                ratioSum += m.value("ratio").toDouble();
        }
        QVERIFY(qAbs(ratioSum - 1.0) < 0.01);
    }

    void entityProbeUnescapesSystemdAndUnwrapsLaunchers() {
        QCOMPARE(EntityProbe::unescapeSystemdUnit("app-Hyprland-gtk\\x2dlaunch-2818e97e.scope"),
                 QStringLiteral("app-Hyprland-gtk-launch-2818e97e.scope"));
        QCOMPARE(EntityProbe::humanizeCoalitionName("app-Hyprland-gtk\\x2dlaunch-2818e97e.scope", "papers", "org.gnome.Papers"),
                 QStringLiteral("Papers"));
        QCOMPARE(EntityProbe::humanizeCoalitionName("app-Hyprland-chromium-bd7ce561.scope", "chromium"),
                 QStringLiteral("Chromium"));
    }

    void mainWindowLoadsCleanlyAndNavigatesAllSixWorkspaces() {
        QTemporaryDir dir;
        const QString langFile = dir.path() + "/language";
        {
            QFile f(langFile);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("zh-CN\n");
        }

        Translator translator(langFile);
        qApp->installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend;

        QStringList warnings;
        QQmlApplicationEngine engine;
        QObject::connect(&engine, &QQmlApplicationEngine::warnings, &engine, [&](const QList<QQmlError> &errs) {
            for (const QQmlError &e : errs) {
                if (!e.toString().contains("layoutDirection"))
                    warnings.push_back(e.toString());
            }
        });
        QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/qml/Main.qml"));
        QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(warnings.join("\n")));

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        QVERIFY(win != nullptr);

        // Verify fullscreen (1280x820), Hyprland 50/50 split (700x860), AND minimum tile (520x420) across all 6 workspaces
        for (const QSize &sz : {QSize(1280, 820), QSize(700, 860), QSize(520, 420)}) {
            win->resize(sz);
            for (int ws = 0; ws < 6; ++ws) {
                backend.setCurrentWorkspace(ws);
                QCoreApplication::processEvents();
                QCOMPARE(backend.currentWorkspace(), ws);
            }
            backend.openXray("pulse.mem");
            QVERIFY(backend.xrayOpen());
            QCoreApplication::processEvents();
            // Jumping from X-Ray to [6] Atlas must preserve the active topic!
            backend.setCurrentWorkspace(5);
            QCOMPARE(backend.atlas()->currentTopic(), QStringLiteral("pulse.mem"));
            backend.setXrayOpen(false);
        }
        translator.cycleLanguage();
        QCoreApplication::processEvents();
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join("\n")));
    }
};

QTEST_MAIN(KeelTests)
#include "keel_tests.moc"
