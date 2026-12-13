#include "grabber.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusUnixFileDescriptor>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QThreadPool>

#include <cerrno>
#include <fcntl.h>
#include <unistd.h>

Q_LOGGING_CATEGORY(lcGrab, "kapture.grab", QtWarningMsg)

struct Grabber::Job {
    Callback done;
    Images images;
    int pending = 0;
    QElapsedTimer timer;
};

namespace
{
struct Shot {
    QByteArray data;
    QVariantMap meta;
    bool dataDone = false;
    bool metaDone = false;
    bool failed = false;
};

QByteArray drain(int fd, qsizetype expected)
{
    QByteArray buf;
    buf.reserve(expected);
    char chunk[1 << 16];
    for (;;) {
        const ssize_t n = ::read(fd, chunk, sizeof chunk);
        if (n > 0) {
            buf.append(chunk, n);
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else {
            break;
        }
    }
    ::close(fd);
    return buf;
}
}

Grabber::Grabber(QObject *parent)
    : QObject(parent)
{
    // One thread per monitor is plenty; keep them alive between captures.
    QThreadPool::globalInstance()->setExpiryTimeout(-1);
}

void Grabber::grab(bool includeCursor, Callback done)
{
    auto job = std::make_shared<Job>();
    job->done = std::move(done);
    job->timer.start();

    const auto screens = QGuiApplication::screens();
    job->pending = screens.size();
    if (screens.isEmpty()) {
        job->done({});
        return;
    }

    for (QScreen *screen : screens) {
        int fds[2];
        if (::pipe2(fds, O_CLOEXEC) != 0) {
            finishOne(job);
            continue;
        }

        auto shot = std::make_shared<Shot>();
        QPointer<QScreen> sp(screen);
        auto complete = [this, job, shot, sp]() {
            // Runs on the GUI thread, once for each half (pixels, reply).
            if (!shot->dataDone || !shot->metaDone)
                return;
            if (!shot->failed && sp) {
                const int w = shot->meta.value(QStringLiteral("width")).toInt();
                const int h = shot->meta.value(QStringLiteral("height")).toInt();
                const int stride = shot->meta.value(QStringLiteral("stride")).toInt();
                const auto fmt = QImage::Format(shot->meta.value(QStringLiteral("format")).toUInt());
                if (w > 0 && h > 0 && shot->data.size() >= qsizetype(stride) * h) {
                    // Wrap the buffer without copying; the image keeps the bytes alive.
                    auto *bytes = new QByteArray(std::move(shot->data));
                    QImage img(reinterpret_cast<const uchar *>(bytes->constData()), w, h, stride, fmt,
                               [](void *p) { delete static_cast<QByteArray *>(p); }, bytes);
                    job->images.insert(sp, img);
                }
            }
            finishOne(job);
        };

        // Reader: drain the pipe on a pool thread.
        const QSize px = screen->geometry().size() * screen->devicePixelRatio();
        const int readFd = fds[0];
        QThreadPool::globalInstance()->start([this, readFd, px, shot, complete]() {
            QByteArray data = drain(readFd, qsizetype(px.width() + 64) * (px.height() + 64) * 4);
            QMetaObject::invokeMethod(this, [shot, complete, data = std::move(data)]() mutable {
                shot->data = std::move(data);
                shot->dataDone = true;
                complete();
            });
        });

        QVariantMap options{
            {QStringLiteral("native-resolution"), true},
            {QStringLiteral("include-cursor"), includeCursor},
        };
        auto msg = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/org/kde/KWin/ScreenShot2"),
                                                  QStringLiteral("org.kde.KWin.ScreenShot2"), QStringLiteral("CaptureScreen"));
        msg << screen->name() << options << QVariant::fromValue(QDBusUnixFileDescriptor(fds[1]));
        ::close(fds[1]); // QDBusUnixFileDescriptor holds its own duplicate

        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, shot, complete, sp]() {
            watcher->deleteLater();
            QDBusPendingReply<QVariantMap> reply = *watcher;
            if (reply.isError()) {
                qWarning("kapture: capturing %s failed: %s", sp ? qPrintable(sp->name()) : "?", qPrintable(reply.error().message()));
                shot->failed = true;
            } else {
                shot->meta = reply.value();
            }
            shot->metaDone = true;
            complete();
        });
    }
}

void Grabber::finishOne(const std::shared_ptr<Job> &job)
{
    if (--job->pending > 0)
        return;
    qCInfo(lcGrab) << "captured" << job->images.size() << "screens in" << job->timer.elapsed() << "ms";
    job->done(job->images);
}
