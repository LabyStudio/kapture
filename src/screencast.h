#pragma once

#include <QObject>
#include <QRect>
#include <QtWaylandClient/QWaylandClientExtension>

#include "qwayland-zkde-screencast-unstable-v1.h"

// One PipeWire video stream from KWin (a region or a window).
class ScreencastStream : public QObject, public QtWayland::zkde_screencast_stream_unstable_v1
{
    Q_OBJECT
public:
    ScreencastStream(::zkde_screencast_stream_unstable_v1 *stream, QObject *parent);
    ~ScreencastStream() override;

Q_SIGNALS:
    void created(uint node, quint64 serial);
    void failed(const QString &error);
    void closed();

protected:
    void zkde_screencast_stream_unstable_v1_created(uint32_t node) override;
    void zkde_screencast_stream_unstable_v1_serial(uint32_t hi, uint32_t lo) override;
    void zkde_screencast_stream_unstable_v1_failed(const QString &error) override;
    void zkde_screencast_stream_unstable_v1_closed() override;

private:
    quint64 m_serial = 0;
    bool m_closed = false;
};

// KWin's screencast protocol (zkde_screencast_unstable_v1), the same one
// Spectacle and the desktop portal use. Needs X-KDE-Wayland-Interfaces in the
// desktop file.
class Screencast : public QWaylandClientExtensionTemplate<Screencast>, public QtWayland::zkde_screencast_unstable_v1
{
    Q_OBJECT
public:
    enum Pointer : uint { Hidden = 1, Embedded = 2, Metadata = 4 };

    Screencast();
    ~Screencast() override;

    // Returns null (and the reason) if the compositor does not offer it.
    ScreencastStream *streamRegion(const QRect &region, qreal scale, Pointer pointer, QObject *parent, QString *error);
    ScreencastStream *streamWindow(const QString &uuid, Pointer pointer, QObject *parent, QString *error);
};
