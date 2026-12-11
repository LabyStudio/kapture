#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QMargins>
#include <QRect>

#include <optional>

namespace KWayland::Client
{
class PlasmaWindowManagement;
class PlasmaVirtualDesktopManagement;
class PlasmaWindow;
}

// Live list of top-level windows from KWin (org_kde_plasma_window_management):
// frame geometry, stacking order and virtual desktop. Purely event-driven.
// Used to pick the window under the cursor and to follow a window that is
// being recorded while it moves or resizes.
class WindowList : public QObject
{
    Q_OBJECT
public:
    struct Window {
        QByteArray uuid;
        QRect geometry; // the window's area (see setIncludeFrame), global logical coordinates
        QString title;
    };

    explicit WindowList(QObject *parent = nullptr);

    // Whether a window's area includes its title bar and borders (the frame)
    // or only its contents. Picking always hits the whole frame.
    void setIncludeFrame(bool include) { m_includeFrame = include; }
    bool includeFrame() const { return m_includeFrame; }

    // Topmost visible window on the current desktop that contains pos.
    std::optional<Window> windowAt(const QPoint &pos) const;
    std::optional<Window> activeWindow() const;
    std::optional<Window> window(const QByteArray &uuid) const;
    // The window's frame (title bar, borders) around its contents, and the
    // frame's size; nullopt when unknown.
    std::optional<std::pair<QMargins, QSize>> frame(const QByteArray &uuid) const;

Q_SIGNALS:
    void geometryChanged(const QByteArray &uuid, const QRect &geometry);
    void windowGone(const QByteArray &uuid);

private:
    bool isVisible(KWayland::Client::PlasmaWindow *w) const;
    Window toWindow(KWayland::Client::PlasmaWindow *w) const;
    QRect area(KWayland::Client::PlasmaWindow *w) const;
    void track(KWayland::Client::PlasmaWindow *w);

    KWayland::Client::PlasmaWindowManagement *m_wm = nullptr;
    KWayland::Client::PlasmaVirtualDesktopManagement *m_vd = nullptr;
    bool m_includeFrame = false;
};
