#include "recorder.h"
#include "config.h"
#include "audiodevices.h"
#include "screencast.h"

#include <PipeWireRecord>

#include <QDir>
#include <cmath>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QProcess>
#include <QTimer>
#include <memory>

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
        m_temp = QStringLiteral("%1/.glint-recording-%2.%3")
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
            qInfo("glint: recording finalized %lld ms after stop (%lld bytes)", m_stopTimer.elapsed(), fi.size());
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
        if (m_record->recordMicrophone() && !mic.isEmpty()) {
            auto *timer = new QTimer(this);
            auto tries = std::make_shared<int>(0);
            connect(timer, &QTimer::timeout, this, [timer, tries, mic]() {
                if (AudioDevices::moveOwnMicrophone(mic) || ++*tries > 40) {
                    if (*tries > 40)
                        qWarning("glint: could not move the microphone stream to %s", qPrintable(mic));
                    timer->deleteLater();
                }
            });
            timer->start(100);
        }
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

void Recorder::cropFrame(const QString &file, const QMargins &margins, const QSize &frame, QObject *context,
                         std::function<void(const QString &)> done)
{
    // 1. The stream's size in pixels gives the scale of the logical margins.
    auto *probe = new QProcess(context);
    QObject::connect(probe, &QProcess::finished, context, [=]() {
        probe->deleteLater();
        const QStringList wh = QString::fromLatin1(probe->readAllStandardOutput()).trimmed().split(QLatin1Char(','));
        const int w = wh.value(0).toInt(), h = wh.value(1).toInt();
        if (w <= 0 || h <= 0 || frame.isEmpty()) {
            done({});
            return;
        }
        const qreal sx = qreal(w) / frame.width(), sy = qreal(h) / frame.height();
        // H.264 crops in steps of 2 pixels (4:2:0); round outwards into the frame.
        const auto even = [](qreal v) { return (int(std::ceil(v)) + 1) & ~1; };
        const int left = even(margins.left() * sx), right = even(margins.right() * sx);
        const int top = even(margins.top() * sy), bottom = even(margins.bottom() * sy);
        if (left + right >= w || top + bottom >= h) {
            done({});
            return;
        }
        // 2. Remux with a new crop rectangle. The values replace the encoder's
        // own crop, which pads the picture to 16-pixel macroblocks.
        const int padRight = (16 - w % 16) % 16, padBottom = (16 - h % 16) % 16;
        const QString cropped = file + QStringLiteral(".crop.mp4");
        auto *ffmpeg = new QProcess(context);
        QObject::connect(ffmpeg, &QProcess::finished, context, [=](int code, QProcess::ExitStatus status) {
            ffmpeg->deleteLater();
            if (status == QProcess::NormalExit && code == 0 && QFileInfo(cropped).size() > 0) {
                done(cropped);
            } else {
                qWarning("glint: cropping the window frame failed: %s", ffmpeg->readAllStandardError().constData());
                QFile::remove(cropped);
                done({});
            }
        });
        ffmpeg->start(QStringLiteral("ffmpeg"),
                      {QStringLiteral("-v"), QStringLiteral("error"), QStringLiteral("-y"), QStringLiteral("-i"), file, QStringLiteral("-map"),
                       QStringLiteral("0"), QStringLiteral("-c"), QStringLiteral("copy"), QStringLiteral("-bsf:v"),
                       QStringLiteral("h264_metadata=crop_left=%1:crop_right=%2:crop_top=%3:crop_bottom=%4")
                           .arg(left).arg(right + padRight).arg(top).arg(bottom + padBottom),
                       QStringLiteral("-movflags"), QStringLiteral("+faststart"), cropped});
    });
    probe->start(QStringLiteral("ffprobe"), {QStringLiteral("-v"), QStringLiteral("error"), QStringLiteral("-select_streams"), QStringLiteral("v:0"),
                                             QStringLiteral("-show_entries"), QStringLiteral("stream=width,height"), QStringLiteral("-of"),
                                             QStringLiteral("csv=p=0"), file});
}
