#pragma once

#include <QElapsedTimer>
#include <QMargins>
#include <QSize>
#include <functional>
#include <QObject>
#include <QPointer>
#include <QRect>

class Config;
class PipeWireRecord;
class Screencast;
class ScreencastStream;

// Records a region or window. KWin streams it over PipeWire; KPipeWire encodes
// it live (VAAPI hardware H.264 when available) together with system sound
// and/or microphone into a temporary file next to the final destination. When
// recording stops the file is already complete, so saving is just a rename.
class Recorder : public QObject
{
    Q_OBJECT
public:
    Recorder(Config *config, Screencast *screencast, QObject *parent = nullptr);
    ~Recorder() override;

    // Makes a copy of a finished MP4 of a window stream with the window frame
    // cut off, without re-encoding (only the H.264 crop rectangle changes), in
    // the background. margins and frame are logical pixels at the start.
    // done() gets the cropped file, or an empty string when it failed.
    static void cropFrame(const QString &file, const QMargins &margins, const QSize &frame, QObject *context,
                          std::function<void(const QString &)> done);

    void startRegion(const QRect &region, qreal scale);
    void startWindow(const QString &uuid);
    void pause();
    void resume();
    void stop();

Q_SIGNALS:
    void failed(const QString &error);
    void finished(const QString &tempFile);

private:
    void begin(ScreencastStream *stream, const QString &error);
    void fail(const QString &error);

    Config *m_config;
    Screencast *m_screencast;
    ScreencastStream *m_stream = nullptr;
    PipeWireRecord *m_record = nullptr;
    QString m_temp;
    bool m_started = false;
    bool m_stopRequested = false;
    bool m_done = false;
    QElapsedTimer m_stopTimer;
};
