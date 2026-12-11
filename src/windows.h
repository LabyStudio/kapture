#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>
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
        QRect geometry; // frame geometry, global logical coordinates
        QString title;
    };

    explicit WindowList(QObject *parent = nullptr);

    // Topmost visible window on the current desktop that contains pos.
    std::optional<Window> windowAt(const QPoint &pos) const;
    std::optional<Window> activeWindow() const;
    std::optional<Window> window(const QByteArray &uuid) const;

Q_SIGNALS:
    void geometryChanged(const QByteArray &uuid, const QRect &geometry);
    void windowGone(const QByteArray &uuid);

private:
    bool isVisible(KWayland::Client::PlasmaWindow *w) const;
    static Window toWindow(KWayland::Client::PlasmaWindow *w);
    void track(KWayland::Client::PlasmaWindow *w);

    KWayland::Client::PlasmaWindowManagement *m_wm = nullptr;
    KWayland::Client::PlasmaVirtualDesktopManagement *m_vd = nullptr;
};
