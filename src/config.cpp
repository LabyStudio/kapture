#include "config.h"

#include <QDateTime>
#include <QDir>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>

Config::Config(QObject *parent)
    : QObject(parent)
    , m_settings(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/kapture/kapture.conf"),
                 QSettings::IniFormat)
{
}

void Config::set(const char *key, const QVariant &v)
{
    if (m_settings.value(key) == v)
        return;
    m_settings.setValue(key, v);
    m_settings.sync();
    Q_EMIT changed();
}

QString Config::defaultDir(const char *base, const char *sub)
{
    const auto loc = qstrcmp(base, "Videos") == 0 ? QStandardPaths::MoviesLocation : QStandardPaths::PicturesLocation;
    QString root = QStandardPaths::writableLocation(loc);
    if (root.isEmpty())
        root = QDir::homePath() + QLatin1Char('/') + QLatin1String(base);
    return root + QLatin1Char('/') + QLatin1String(sub);
}

QString Config::newFileName(bool recording) const
{
    return previewFileName(recording ? recordingPattern() : screenshotPattern(), recording);
}

QString Config::previewFileName(const QString &pattern, bool recording) const
{
    // The pattern is a QDateTime format; quoted text stays literal.
    QString name = QDateTime::currentDateTime().toString(pattern);
    name.replace(QLatin1Char('/'), QLatin1Char('_'));
    return name.isEmpty() ? (recording ? QStringLiteral("Recording") : QStringLiteral("Screenshot")) : name;
}

QString Config::urlToPath(const QUrl &url) const
{
    return url.isLocalFile() ? url.toLocalFile() : url.toString();
}

void Config::openShortcutSettings() const
{
    QProcess::startDetached(QStringLiteral("systemsettings"), {QStringLiteral("kcm_keys"), QStringLiteral("--args"), QStringLiteral("kapture")});
}
