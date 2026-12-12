#include "screencast.h"

#include <wayland-client-protocol.h>

ScreencastStream::ScreencastStream(::zkde_screencast_stream_unstable_v1 *stream, QObject *parent)
    : QObject(parent)
    , QtWayland::zkde_screencast_stream_unstable_v1(stream)
{
}

ScreencastStream::~ScreencastStream()
{
    if (isInitialized())
        close();
}

void ScreencastStream::zkde_screencast_stream_unstable_v1_created(uint32_t node)
{
    Q_EMIT created(node, m_serial);
}

void ScreencastStream::zkde_screencast_stream_unstable_v1_serial(uint32_t hi, uint32_t lo)
{
    m_serial = (quint64(hi) << 32) | lo;
}

void ScreencastStream::zkde_screencast_stream_unstable_v1_failed(const QString &error)
{
    Q_EMIT failed(error);
}

void ScreencastStream::zkde_screencast_stream_unstable_v1_closed()
{
    Q_EMIT closed();
}

Screencast::Screencast()
    : QWaylandClientExtensionTemplate<Screencast>(6)
{
    initialize();
}

Screencast::~Screencast()
{
    if (isInitialized())
        destroy();
}

ScreencastStream *Screencast::streamRegion(const QRect &region, qreal scale, Pointer pointer, QObject *parent, QString *error)
{
    if (!isActive()) {
        *error = QStringLiteral("KWin's screencast interface is not available. Is Kapture's desktop file installed?");
        return nullptr;
    }
    if (QtWayland::zkde_screencast_unstable_v1::version() < 3) {
        *error = QStringLiteral("This KWin cannot record a region.");
        return nullptr;
    }
    auto *s = stream_region(region.x(), region.y(), region.width(), region.height(), wl_fixed_from_double(scale), pointer);
    return new ScreencastStream(s, parent);
}

ScreencastStream *Screencast::streamWindow(const QString &uuid, Pointer pointer, QObject *parent, QString *error)
{
    if (!isActive()) {
        *error = QStringLiteral("KWin's screencast interface is not available. Is Kapture's desktop file installed?");
        return nullptr;
    }
    return new ScreencastStream(stream_window(uuid, pointer), parent);
}
