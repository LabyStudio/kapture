#include "overlay.h"
#include "session.h"

#include <LayerShellQt/Window>

#include <QLoggingCategory>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QSGImageNode>
#include <QScreen>

Q_LOGGING_CATEGORY(lcOverlay, "kapture.overlay", QtWarningMsg)

ScreenImage::ScreenImage(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
}

void ScreenImage::setImage(const QImage &image)
{
    if (image.cacheKey() == m_image.cacheKey())
        return;
    m_image = image;
    m_dirty = true;
    update();
    Q_EMIT imageChanged();
}

QSGNode *ScreenImage::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    auto *node = static_cast<QSGImageNode *>(old);
    if (m_image.isNull()) {
        delete node;
        return nullptr;
    }
    if (!node) {
        node = window()->createImageNode();
        node->setOwnsTexture(true);
        m_dirty = true;
    }
    if (m_dirty) {
        m_dirty = false;
        node->setTexture(window()->createTextureFromImage(m_image));
        // The image is in native pixels and the item covers the monitor, so
        // texels map 1:1 to screen pixels: no filtering needed.
        node->setFiltering(QSGTexture::Nearest);
    }
    node->setRect(boundingRect());
    return node;
}

Overlay::Overlay(QScreen *screen, QQmlEngine *engine)
    : m_screen(screen)
{
    setScreen(screen);
    setGeometry(screen->geometry());
    setColor(Qt::transparent);
    setFlag(Qt::FramelessWindowHint);
    setTitle(QStringLiteral("Kapture"));
    setPersistentGraphics(true);
    setPersistentSceneGraph(true);

    auto *ls = LayerShellQt::Window::get(this);
    ls->setLayer(LayerShellQt::Window::LayerOverlay);
    ls->setScope(QStringLiteral("kapture"));
    ls->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorTop | LayerShellQt::Window::AnchorBottom
                                                 | LayerShellQt::Window::AnchorLeft | LayerShellQt::Window::AnchorRight));
    ls->setExclusiveZone(-1);
    ls->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityExclusive);
    ls->setScreen(screen);
    ls->setWantsToBeOnActiveScreen(false);

    connect(screen, &QScreen::geometryChanged, this, [this](const QRect &g) {
        setGeometry(g);
        Q_EMIT screenRectChanged();
    });

    QQmlComponent component(engine, QStringLiteral("Kapture"), QStringLiteral("Overlay"));
    QObject *obj = component.createWithInitialProperties({{QStringLiteral("overlay"), QVariant::fromValue(this)}});
    m_root = qobject_cast<QQuickItem *>(obj);
    if (!m_root) {
        qFatal("kapture: cannot load Overlay.qml: %s", qPrintable(component.errorString()));
    }
    m_root->setParentItem(contentItem());
    m_root->setParent(this);
}

Overlay::~Overlay() = default;

QRectF Overlay::screenRect() const
{
    return m_screen ? QRectF(m_screen->geometry()) : QRectF();
}

void Overlay::start(Session *session, const QImage &image, const QElapsedTimer &since)
{
    {
        auto conn = std::make_shared<QMetaObject::Connection>();
        *conn = connect(this, &QQuickWindow::frameSwapped, this, [this, since, conn]() {
            qCInfo(lcOverlay) << "first frame on" << (m_screen ? m_screen->name() : QString()) << "after" << since.elapsed() << "ms"
                              << "root" << m_root->size() << "window" << size() << "image" << m_image.size() << m_image.format()
                              << "selection" << (m_session ? m_session->selection() : QRectF()) << "mode" << (m_session ? int(m_session->mode()) : -1);
            disconnect(*conn);
        }, Qt::DirectConnection);
    }
    if (m_session)
        disconnect(m_session, nullptr, this, nullptr);
    m_session = session;
    m_image = image;
    Q_EMIT sessionChanged();
    connect(session, &Session::modeChanged, this, &Overlay::updateInput);
    connect(session, &Session::toolbarChanged, this, &Overlay::updateInput);
    connect(session, &Session::selectionChanged, this, &Overlay::updateInput);
    connect(session, &Session::draggingChanged, this, &Overlay::updateInput);
    connect(session, &Session::suspendedChanged, this, &Overlay::updateInput);
    connect(session, &Session::menuRectChanged, this, &Overlay::updateInput);
    updateInput();
}

void Overlay::stop()
{
    hide();
    if (m_session)
        disconnect(m_session, nullptr, this, nullptr);
    m_session = nullptr;
    m_image = QImage();
    Q_EMIT sessionChanged();
}

// Frozen: the overlay takes all input. Recording: only the toolbar (and the
// selection border, while it can still be adjusted) takes input; everything
// else clicks through, and the keyboard stays with the game or app below.
void Overlay::updateInput()
{
    if (!m_session)
        return;
    auto *ls = LayerShellQt::Window::get(this);
    const QRectF screen = screenRect();

    if (m_session->suspended()) {
        hide();
        return;
    }
    if (m_session->frozen()) {
        if (!m_keyboard) {
            ls->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityExclusive);
            m_keyboard = true;
        }
        setMask(QRegion());
        if (!isVisible())
            show();
        return;
    }

    if (m_keyboard) {
        ls->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
        m_keyboard = false;
    }

    const QRectF sel = m_session->selection();
    const QRectF bar = m_session->toolbarRect();
    const bool hasBar = screen.intersects(bar);
    const bool hasSel = screen.intersects(sel.adjusted(-4, -4, 4, 4));
    if (!hasBar && !hasSel && !m_session->dragging()) {
        // Nothing to show here: keep this monitor completely untouched.
        hide();
        return;
    }

    QRegion input;
    if (hasBar)
        input += bar.translated(-screen.topLeft()).toAlignedRect();
    if (screen.intersects(m_session->menuRect()))
        input += m_session->menuRect().translated(-screen.topLeft()).toAlignedRect();
    if (screen.intersects(m_session->gripRect()))
        input += m_session->gripRect().translated(-screen.topLeft()).toAlignedRect();
    if (m_session->adjustable()) {
        const QRect outer = sel.adjusted(-10, -10, 10, 10).translated(-screen.topLeft()).toAlignedRect();
        const QRect inner = sel.adjusted(8, 8, -8, -8).translated(-screen.topLeft()).toAlignedRect();
        input += QRegion(outer).subtracted(inner.isValid() ? QRegion(inner) : QRegion());
    }
    if (input.isEmpty())
        input = QRegion(0, 0, 1, 1); // an empty mask would mean "everything"
    setMask(input);
    if (!isVisible())
        show();
}
