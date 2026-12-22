#pragma once

#include <QObject>
#include <QProcess>
#include <QSize>
#include <QStringList>

// Turns a finished video into an animated GIF or WebP with the ffmpeg program,
// reporting progress. These formats are encoded on the CPU, too slowly to do it
// live for large areas.
class Converter : public QObject
{
    Q_OBJECT
public:
    // Whether the ffmpeg program is installed.
    static bool available();

    explicit Converter(QObject *parent = nullptr);
    ~Converter() override; // stops a running conversion and removes its files

    // size: the recorded size in pixels if known. Video needs even sizes, so
    // the encoder may have added a black line, which is cut off again.
    void start(const QString &video, const QString &output, int quality, const QSize &size);

Q_SIGNALS:
    void progressChanged(qreal progress); // 0..1
    void finished(bool ok);

private:
    struct Pass {
        QStringList args;
        qreal share; // of the whole progress
    };
    void next();
    void readProgress();
    void readLog();
    void done(bool ok);

    QProcess m_process;
    QList<Pass> m_passes;
    QString m_output;
    QString m_palette;
    QByteArray m_log;
    QByteArray m_line;
    qreal m_duration = 0; // seconds, from ffmpeg's description of the input
    qreal m_base = 0; // progress of the completed passes
    qreal m_share = 0;
    bool m_ok = false;
};
