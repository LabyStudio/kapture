#include "recorder.h"
#include "config.h"
#include "audiodevices.h"
#include "screencast.h"

#include <PipeWireRecord>

#include <QDir>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QTimer>
#include <memory>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(lcRecorder, "kapture.recorder", QtWarningMsg)

Recorder::Recorder(Config *config, Screencast *screencast, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_screencast(screencast)
{
}

Recorder::~Recorder()
{
    if (m_record && m_record->state() != PipeWireBaseEncodedStream::Idle)
        m_record->stop();
    if (!m_done && !m_temp.isEmpty())
        QFile::remove(m_temp);
}

void Recorder::startRegion(const QRect &region, qreal scale)
{
    QString error;
    const auto pointer = m_config->recordCursor() ? Screencast::Embedded : Screencast::Hidden;
    begin(m_screencast->streamRegion(region, scale, pointer, this, &error), error);
}

void Recorder::startWindow(const QString &uuid)
{
    QString error;
    const auto pointer = m_config->recordCursor() ? Screencast::Embedded : Screencast::Hidden;
    begin(m_screencast->streamWindow(uuid, pointer, this, &error), error);
}

void Recorder::fail(const QString &error)
{
    if (m_done)
        return;
    m_done = true;
    // Stop encoding: an error mid-recording would otherwise keep the encoder
    // running (GPU, disk) into the deleted file until the session ends.
    if (m_record && m_record->state() != PipeWireBaseEncodedStream::Idle)
        m_record->stop();
    if (!m_temp.isEmpty())
        QFile::remove(m_temp);
    m_temp.clear();
    Q_EMIT failed(error);
}

void Recorder::begin(ScreencastStream *stream, const QString &error)
{
    if (!stream) {
        fail(error);
        return;
    }
    m_stream = stream;
    connect(stream, &ScreencastStream::failed, this, [this](const QString &e) {
        fail(QStringLiteral("KWin could not start the recording: %1").arg(e));
    });
    connect(stream, &ScreencastStream::closed, this, [this]() {
        // The window closed or the output vanished: finish what we have.
        if (m_started)
            stop();
    });
    connect(stream, &ScreencastStream::created, this, [this](uint node, quint64 serial) {
        if (m_stopRequested) {
            fail(QString());
            return;
        }
        const QString format = m_config->format();
        m_record = new PipeWireRecord(this);
        using E = PipeWireBaseEncodedStream;
        E::Encoder encoder = format == QLatin1String("gif") ? E::Gif
            : format == QLatin1String("webp")              ? E::WebP
            : format == QLatin1String("webm")              ? E::VP9
                                                           : E::H264Main;
        const auto supported = m_record->suggestedEncoders();
        if (!supported.contains(encoder) && !supported.isEmpty())
            encoder = supported.first();
        m_record->setEncoder(encoder);

        int fps = qBound(1, m_config->fps(), 240);
        if (encoder == E::Gif || encoder == E::WebP)
            fps = qMin(fps, 30); // animated images: more frames only cost size
        m_record->setMaxFramerate(fps, 1);
        m_record->setQuality(quint8(qBound(0, m_config->quality(), 100)));
        m_record->setRecordSystemAudio(m_config->systemAudio() && encoder != E::Gif && encoder != E::WebP);
        m_record->setRecordMicrophone(m_config->microphone() && encoder != E::Gif && encoder != E::WebP);

        // Temp file in the destination folder, so saving is a rename.
        const QString dir = m_config->recordingDir();
        QDir().mkpath(dir);
        m_temp = QStringLiteral("%1/.kapture-recording-%2.%3")
                     .arg(dir)
                     .arg(QRandomGenerator::global()->generate(), 8, 16, QLatin1Char('0'))
                     .arg(m_record->extension());
        m_record->setOutput(m_temp);
        if (serial)
            m_record->setObjectSerial(serial);
        else
            m_record->setNodeId(node);

        connect(m_record, &PipeWireRecord::errorFound, this, [this](const QString &e) {
            fail(QStringLiteral("Recording failed: %1").arg(e));
        });
        connect(m_record, &PipeWireRecord::stateChanged, this, [this]() {
            if (m_record->state() != PipeWireBaseEncodedStream::Idle || !m_stopRequested || m_done)
                return;
            m_done = true;
            const QFileInfo fi(m_temp);
            qCDebug(lcRecorder, "recording finalized %lld ms after stop (%lld bytes)", m_stopTimer.elapsed(), fi.size());
            if (fi.exists() && fi.size() > 0) {
                Q_EMIT finished(m_temp);
            } else {
                QFile::remove(m_temp);
                Q_EMIT failed(QStringLiteral("The recording is empty."));
            }
        });
        m_started = true;
        m_record->start();

        // A chosen microphone: move our input stream there as soon as it exists.
        const QString mic = m_config->micDevice();
        if (m_record->recordMicrophone() && !mic.isEmpty())
            moveMicrophone(mic, 0);
    });
}

void Recorder::pause()
{
    if (m_record)
        m_record->pause();
}

void Recorder::resume()
{
    if (m_record)
        m_record->resume();
}

void Recorder::stop()
{
    if (m_stopRequested)
        return;
    m_stopRequested = true;
    m_stopTimer.start();
    if (!m_record) {
        fail(QStringLiteral("The recording had not started yet."));
        return;
    }
    if (m_record->state() == PipeWireBaseEncodedStream::Idle) {
        Q_EMIT m_record->stateChanged();
        return;
    }
    m_record->stop();
}

// Tries every 100 ms (asynchronously) until KPipeWire's microphone stream
// exists, for up to about 4 s.
void Recorder::moveMicrophone(const QString &nodeName, int attempt)
{
    AudioDevices::moveOwnMicrophone(nodeName, this, [this, nodeName, attempt](bool moved) {
        if (moved || m_done)
            return;
        if (attempt >= 40) {
            qCWarning(lcRecorder, "could not move the microphone stream to %s", qPrintable(nodeName));
            return;
        }
        QTimer::singleShot(100, this, [this, nodeName, attempt]() { moveMicrophone(nodeName, attempt + 1); });
    });
}
