#include "converter.h"

#include <QFile>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QStandardPaths>

Q_LOGGING_CATEGORY(lcConverter, "kapture.converter", QtWarningMsg)

static QString ffmpeg()
{
    return QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
}

bool Converter::available()
{
    return !ffmpeg().isEmpty();
}

Converter::Converter(QObject *parent)
    : QObject(parent)
{
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &Converter::readProgress);
    connect(&m_process, &QProcess::readyReadStandardError, this, &Converter::readLog);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            done(false);
    });
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        if (status != QProcess::NormalExit || code != 0) {
            qCWarning(lcConverter, "ffmpeg failed (%d): %s", code, m_log.right(2000).constData());
            done(false);
            return;
        }
        m_base += m_share;
        next();
    });
}

Converter::~Converter()
{
    m_process.disconnect(this);
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(1000);
    }
    if (!m_palette.isEmpty())
        QFile::remove(m_palette);
    if (!m_ok && !m_output.isEmpty())
        QFile::remove(m_output);
}

void Converter::start(const QString &video, const QString &output, int quality, const QSize &size)
{
    m_output = output;
    const QStringList input{QStringLiteral("-hide_banner"), QStringLiteral("-nostats"), QStringLiteral("-nostdin"),
                            QStringLiteral("-y"), QStringLiteral("-i"), video};

    // Report the time of every frame on stdout (ffmpeg's own -progress stays
    // silent until the first output frame, which the palette pass only writes
    // at its end).
    QString source = QStringLiteral("metadata=mode=add:key=kapture:value=1,metadata=mode=print:file=pipe\\\\:1:direct=1");
    if (!size.isEmpty()) {
        source += QStringLiteral(",crop=w=if(eq(iw-%1\\,1)\\,%1\\,iw):h=if(eq(ih-%2\\,1)\\,%2\\,ih):x=0:y=0:exact=1")
                      .arg(size.width())
                      .arg(size.height());
    }

    // KPipeWire encodes BT.709 without saying so in the file; ffmpeg would
    // guess BT.601 and shift the colours. WebP itself is always BT.601.
    const bool gif = output.endsWith(QLatin1String(".gif"));
    source += gif ? QStringLiteral(",scale=in_color_matrix=bt709,format=bgra")
                  : QStringLiteral(",scale=in_color_matrix=bt709:out_color_matrix=bt601:out_range=tv,format=yuv420p");

    if (gif) {
        // One palette for the whole recording, then the GIF made with it: much
        // faster than a palette per frame, smaller, and without flicker.
        m_palette = output + QStringLiteral(".palette.png");
        m_passes = {
            {input + QStringList{QStringLiteral("-vf"), source + QStringLiteral(",palettegen"),
                                 QStringLiteral("-frames:v"), QStringLiteral("1"), QStringLiteral("-update"), QStringLiteral("1"), m_palette},
             0.4},
            {input + QStringList{QStringLiteral("-i"), m_palette, QStringLiteral("-filter_complex"),
                                 QStringLiteral("[0:v]%1[v];[v][1:v]paletteuse=dither=bayer:bayer_scale=5:diff_mode=rectangle").arg(source),
                                 QStringLiteral("-fps_mode"), QStringLiteral("passthrough"), QStringLiteral("-loop"), QStringLiteral("0"), output},
             0.6},
        };
    } else {
        m_passes = {
            {input + QStringList{QStringLiteral("-vf"), source, QStringLiteral("-an"), QStringLiteral("-c:v"), QStringLiteral("libwebp_anim"),
                                 QStringLiteral("-quality"), QString::number(quality), QStringLiteral("-fps_mode"), QStringLiteral("passthrough"),
                                 QStringLiteral("-loop"), QStringLiteral("0"), output},
             1.0},
        };
    }
    next();
}

void Converter::next()
{
    if (m_passes.isEmpty()) {
        done(true);
        return;
    }
    const Pass pass = m_passes.takeFirst();
    m_share = pass.share;
    m_log.clear();
    m_line.clear();
    m_process.start(ffmpeg(), pass.args);
}

void Converter::readLog()
{
    m_log += m_process.readAllStandardError();
    if (m_duration <= 0) {
        static const QRegularExpression re(QStringLiteral("Duration: (\\d+):(\\d+):(\\d+\\.\\d+)"));
        const auto m = re.match(QString::fromUtf8(m_log));
        if (m.hasMatch())
            m_duration = m.captured(1).toInt() * 3600 + m.captured(2).toInt() * 60 + m.captured(3).toDouble();
    }
}

void Converter::readProgress()
{
    m_line += m_process.readAllStandardOutput();
    const qsizetype end = m_line.lastIndexOf('\n');
    const qsizetype at = end < 0 ? -1 : m_line.lastIndexOf("pts_time:", end);
    if (at < 0)
        return;
    const double time = m_line.mid(at + 9, end - at - 9).split('\n').first().trimmed().toDouble();
    m_line.remove(0, end + 1);
    if (m_duration > 0)
        Q_EMIT progressChanged(qBound(0.0, m_base + m_share * qMin(1.0, time / m_duration), 1.0));
}

void Converter::done(bool ok)
{
    m_ok = ok && QFile(m_output).size() > 0;
    Q_EMIT finished(m_ok);
}
