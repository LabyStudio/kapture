#pragma once

#include <QElapsedTimer>
#include <QImage>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QtQmlIntegration/qqmlintegration.h>

class QQmlEngine;
class Session;
Q_MOC_INCLUDE("session.h")

// Shows a frozen screen image, uploaded once as a texture.
class ScreenImage : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QImage image READ image WRITE setImage NOTIFY imageChanged)
public:
    explicit ScreenImage(QQuickItem *parent = nullptr);
    QImage image() const { return m_image; }
    void setImage(const QImage &image);

Q_SIGNALS:
    void imageChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    QImage m_image;
    bool m_dirty = false;
};

// A full-screen layer-shell surface on one monitor (above everything, even
// fullscreen games). Created once at startup and reused, so showing it on the
// hotkey only costs the screenshot and one frame.
class Overlay : public QQuickWindow
{
    Q_OBJECT
    QML_NAMED_ELEMENT(OverlayWindow)
    QML_UNCREATABLE("created by Kapture")
    Q_PROPERTY(Session *session READ session NOTIFY sessionChanged)
    Q_PROPERTY(QImage image READ image NOTIFY sessionChanged)
    // This monitor in global logical coordinates.
    Q_PROPERTY(QRectF screenRect READ screenRect NOTIFY screenRectChanged)

public:
    Overlay(QScreen *screen, QQmlEngine *engine);
    ~Overlay() override;

    QScreen *targetScreen() const { return m_screen; }
    Session *session() const { return m_session; }
    QImage image() const { return m_image; }
    QRectF screenRect() const;

    void start(Session *session, const QImage &image, const QElapsedTimer &since);
    void stop();

Q_SIGNALS:
    void sessionChanged();
    void screenRectChanged();

private:
    void updateInput();

    QPointer<QScreen> m_screen;
    QPointer<Session> m_session;
    QImage m_image;
    QQuickItem *m_root = nullptr;
    bool m_keyboard = true;
};
