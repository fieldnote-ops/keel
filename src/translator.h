#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QJsonValue>
#include <QLocale>
#include <QReadWriteLock>
#include <QTimer>
#include <QTranslator>

// Follows Omarchy's ~/.config/omarchy/language live, plus instant in-app
// bilingual override (auto / zh-CN / en) via Ctrl+L.
class Translator : public QTranslator {
    Q_OBJECT
    Q_PROPERTY(QString language READ language NOTIFY changed)
    Q_PROPERTY(QString overrideMode READ overrideMode NOTIFY changed)
    Q_PROPERTY(bool isChinese READ isChinese NOTIFY changed)

public:
    explicit Translator(const QString &languageFile = {}, const QString &catalogDirectory = ":/i18n",
                        QObject *parent = nullptr);
    ~Translator() override;

    QString language() const;
    QString overrideMode() const;
    bool isChinese() const { return language().startsWith("zh"); }
    bool isEmpty() const override;
    QString translate(const char *context, const char *sourceText, const char *disambiguation = nullptr,
                      int n = -1) const override;

    Q_INVOKABLE void setOverrideMode(const QString &mode);
    Q_INVOKABLE void cycleLanguage();

    static QString readLanguage(const QString &path);
    static QString pluralCategory(const QString &language, long long count);
    static QLocale formatLocale(const QString &language);

signals:
    void changed();

private:
    void reload(bool force = false);

    QString m_languageFile;
    QString m_catalogDirectory;
    struct Entry {
        QJsonValue value;
        QString language;
    };

    mutable QReadWriteLock m_lock;
    QString m_language;
    QString m_overrideMode = "auto";
    QHash<QString, Entry> m_strings;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
};
