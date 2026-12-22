#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QSize>

class Config;
class Converter;
class PipeWireRecord;
class Screencast;
class ScreencastStream;

// Records a region or window. KWin streams it over PipeWire; KPipeWire encodes
// it live (VAAPI hardware H.264 when available) together with system sound
// and/or microphone into a temporary file next to the final destination. When
// recording stops the file is already complete, so saving is just a rename.
// GIF and WebP are the exception: only the CPU can encode them, too slowly for
// large areas, so they are recorded as video and converted after the stop.
class Recorder : public QObject
{
    Q_OBJECT
public:
    Recorder(Config *config, Screencast *screencast, QObject *parent = nullptr);
    ~Recorder() override;

    void startRegion(const QRect &region, qreal scale);
    void startWindow(const QString &uuid);
    void pause();
    void resume();
    void stop();
    void discard(); // stop, and do not convert: the take is thrown away
    bool converting() const { return m_converter; }
    void cancelConversion(); // throws the take away; no signal follows

Q_SIGNALS:
    void failed(const QString &error);
    void finished(const QString &tempFile);
    void convertProgress(qreal progress); // 0..1, GIF and WebP only

private:
    void begin(ScreencastStream *stream, const QString &error);
    void fail(const QString &error);
    void convert();
    void moveMicrophone(const QString &nodeName, int attempt);

    Config *m_config;
    Screencast *m_screencast;
    ScreencastStream *m_stream = nullptr;
    PipeWireRecord *m_record = nullptr;
    Converter *m_converter = nullptr;
    QString m_temp;
    QString m_convertTo; // "gif", "webp" or empty: no conversion
    QSize m_size; // recorded pixels, if known
    bool m_started = false;
    bool m_stopRequested = false;
    bool m_done = false;
    QElapsedTimer m_stopTimer;
};
