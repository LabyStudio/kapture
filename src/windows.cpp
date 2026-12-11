#include "windows.h"

#include <KWayland/Client/connection_thread.h>
#include <KWayland/Client/plasmavirtualdesktop.h>
#include <KWayland/Client/plasmawindowmanagement.h>
#include <KWayland/Client/registry.h>

#include <QCoreApplication>

using namespace KWayland::Client;

WindowList::WindowList(QObject *parent)
    : QObject(parent)
{
    auto *conn = ConnectionThread::fromApplication(this);
    if (!conn) {
        qWarning("glint: not running on Wayland, window picking is disabled");
        return;
    }
    auto *registry = new Registry(this);
    registry->create(conn);
    connect(registry, &Registry::plasmaWindowManagementAnnounced, this, [this, registry](quint32 name, quint32 version) {
        m_wm = registry->createPlasmaWindowManagement(name, version, this);
        connect(m_wm, &PlasmaWindowManagement::windowCreated, this, &WindowList::track);
    });
    connect(registry, &Registry::plasmaVirtualDesktopManagementAnnounced, this, [this, registry](quint32 name, quint32 version) {
        m_vd = registry->createPlasmaVirtualDesktopManagement(name, version, this);
    });
    registry->setup();
}

void WindowList::track(PlasmaWindow *w)
{
    const auto changed = [this, w]() {
        Q_EMIT geometryChanged(w->uuid(), area(w));
    };
    connect(w, &PlasmaWindow::geometryChanged, this, changed);
    connect(w, &PlasmaWindow::clientGeometryChanged, this, changed);
    connect(w, &PlasmaWindow::unmapped, this, [this, w]() {
        Q_EMIT windowGone(w->uuid());
    });
    connect(w, &PlasmaWindow::minimizedChanged, this, [this, w]() {
        if (w->isMinimized())
            Q_EMIT windowGone(w->uuid());
    });
}

bool WindowList::isVisible(PlasmaWindow *w) const
{
    if (!w->isValid() || w->isMinimized() || w->geometry().isEmpty())
        return false;
    if (w->isOnAllDesktops() || !m_vd)
        return true;
    const QStringList on = w->plasmaVirtualDesktops();
    if (on.isEmpty())
        return true;
    for (PlasmaVirtualDesktop *d : m_vd->desktops()) {
        if (d->isActive() && on.contains(d->id()))
            return true;
    }
    return false;
}

QRect WindowList::area(PlasmaWindow *w) const
{
    const QRect client = w->clientGeometry(); // empty with an old KWin
    return m_includeFrame || client.isEmpty() ? w->geometry() : client;
}

WindowList::Window WindowList::toWindow(PlasmaWindow *w) const
{
    return {w->uuid(), area(w), w->title()};
}

std::optional<WindowList::Window> WindowList::windowAt(const QPoint &pos) const
{
    if (!m_wm)
        return std::nullopt;
    QHash<QByteArray, PlasmaWindow *> byUuid;
    for (PlasmaWindow *w : m_wm->windows())
        byUuid.insert(w->uuid(), w);
    const auto order = m_wm->stackingOrderUuids(); // bottom-most first
    for (auto it = order.crbegin(); it != order.crend(); ++it) {
        PlasmaWindow *w = byUuid.value(*it);
        if (w && isVisible(w) && w->geometry().contains(pos))
            return toWindow(w);
    }
    return std::nullopt;
}

std::optional<WindowList::Window> WindowList::activeWindow() const
{
    if (!m_wm)
        return std::nullopt;
    for (PlasmaWindow *w : m_wm->windows()) {
        if (w->isActive() && isVisible(w))
            return toWindow(w);
    }
    return std::nullopt;
}

std::optional<WindowList::Window> WindowList::window(const QByteArray &uuid) const
{
    if (!m_wm)
        return std::nullopt;
    for (PlasmaWindow *w : m_wm->windows()) {
        if (w->uuid() == uuid && w->isValid())
            return toWindow(w);
    }
    return std::nullopt;
}

std::optional<std::pair<QMargins, QSize>> WindowList::frame(const QByteArray &uuid) const
{
    if (!m_wm)
        return std::nullopt;
    for (PlasmaWindow *w : m_wm->windows()) {
        if (w->uuid() != uuid || !w->isValid())
            continue;
        const QRect f = w->geometry(), c = w->clientGeometry();
        if (c.isEmpty() || !f.contains(c))
            return std::nullopt;
        return std::make_pair(QMargins(c.left() - f.left(), c.top() - f.top(), f.right() - c.right(), f.bottom() - c.bottom()), f.size());
    }
    return std::nullopt;
}
