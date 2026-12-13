#include "audiodevices.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSet>
#include <QTimer>
#include <algorithm>

namespace
{
// Runs pw-dump without blocking; done() gets the parsed objects (empty on
// any failure, also after a 3 s timeout).
void dump(QObject *context, std::function<void(const QJsonArray &)> done)
{
    auto *p = new QProcess(context);
    auto finish = [p, done](const QJsonArray &result) {
        if (p->property("done").toBool())
            return;
        p->setProperty("done", true);
        p->deleteLater();
        done(result);
    };
    QObject::connect(p, &QProcess::finished, context, [p, finish]() {
        finish(QJsonDocument::fromJson(p->readAllStandardOutput()).array());
    });
    QObject::connect(p, &QProcess::errorOccurred, context, [p, finish](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart || e == QProcess::Timedout || e == QProcess::Crashed) {
            p->kill();
            finish({});
        }
    });
    QTimer::singleShot(3000, p, [p, finish]() {
        p->kill();
        finish({});
    });
    p->start(QStringLiteral("pw-dump"), {QStringLiteral("--no-colors")});
}

QJsonObject props(const QJsonValue &o)
{
    return o[QLatin1String("info")][QLatin1String("props")].toObject();
}
}

static QVariantList parseInputs(const QJsonArray &objects)
{
    QList<QVariantMap> list;
    for (const QJsonValue o : objects) {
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

void AudioDevices::inputs(QObject *context, std::function<void(const QVariantList &)> done)
{
    dump(context, [done](const QJsonArray &objects) { done(parseInputs(objects)); });
}

static bool moveIn(const QJsonArray &objects, const QString &nodeName)
{
    const QString pid = QString::number(QCoreApplication::applicationPid());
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
        return QProcess::startDetached(QStringLiteral("pw-metadata"),
                                       {QStringLiteral("-n"), QStringLiteral("default"), id, QStringLiteral("target.object"), nodeName});
    }
    return false;
}

void AudioDevices::moveOwnMicrophone(const QString &nodeName, QObject *context, std::function<void(bool)> done)
{
    dump(context, [nodeName, done](const QJsonArray &objects) { done(moveIn(objects, nodeName)); });
}
