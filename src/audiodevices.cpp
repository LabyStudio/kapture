#include "audiodevices.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSet>
#include <algorithm>

namespace
{
QJsonArray dump()
{
    QProcess p;
    p.start(QStringLiteral("pw-dump"), {QStringLiteral("--no-colors")});
    if (!p.waitForFinished(2000))
        return {};
    return QJsonDocument::fromJson(p.readAllStandardOutput()).array();
}

QJsonObject props(const QJsonValue &o)
{
    return o[QLatin1String("info")][QLatin1String("props")].toObject();
}
}

QVariantList AudioDevices::inputs()
{
    QList<QVariantMap> list;
    for (const QJsonValue o : dump()) {
        const QJsonObject p = props(o);
        if (p.value(QLatin1String("media.class")).toString() != QLatin1String("Audio/Source"))
            continue;
        QString label = p.value(QLatin1String("node.description")).toString();
        if (label.isEmpty())
            label = p.value(QLatin1String("node.nick")).toString();
        const QString name = p.value(QLatin1String("node.name")).toString();
        list << QVariantMap{{QStringLiteral("value"), name}, {QStringLiteral("text"), label.isEmpty() ? name : label}};
    }
    std::sort(list.begin(), list.end(), [](const QVariantMap &a, const QVariantMap &b) {
        return a.value(QStringLiteral("text")).toString().localeAwareCompare(b.value(QStringLiteral("text")).toString()) < 0;
    });
    QVariantList out;
    for (const QVariantMap &m : std::as_const(list))
        out << m;
    return out;
}

bool AudioDevices::moveOwnMicrophone(const QString &nodeName)
{
    const QString pid = QString::number(QCoreApplication::applicationPid());
    const QJsonArray objects = dump();
    // The process id is on the client object; streams name their client.
    QSet<qint64> ownClients;
    for (const QJsonValue o : objects) {
        if (o[QLatin1String("type")].toString() == QLatin1String("PipeWire:Interface:Client")
            && props(o).value(QLatin1String("application.process.id")).toVariant().toString() == pid)
            ownClients.insert(o[QLatin1String("id")].toInteger());
    }
    for (const QJsonValue o : objects) {
        const QJsonObject p = props(o);
        if (p.value(QLatin1String("media.class")).toString() != QLatin1String("Stream/Input/Audio"))
            continue;
        if (!ownClients.contains(p.value(QLatin1String("client.id")).toInteger()))
            continue;
        // The system sound stream captures a sink; only the microphone one moves.
        if (p.value(QLatin1String("stream.capture.sink")).toVariant().toBool())
            continue;
        const QString id = QString::number(o[QLatin1String("id")].toInteger());
        return QProcess::execute(QStringLiteral("pw-metadata"),
                                 {QStringLiteral("-n"), QStringLiteral("default"), id, QStringLiteral("target.object"), nodeName})
            == 0;
    }
    return false;
}
