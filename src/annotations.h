#pragma once

#include <QColor>
#include <QImage>
#include <QList>
#include <QPointF>
#include <QQuickPaintedItem>
#include <QString>
#include <QtQmlIntegration/qqmlintegration.h>

#include <functional>

class QPainter;
class Session;
Q_MOC_INCLUDE("session.h")

// One drawn element. All coordinates are global logical (desktop) coordinates,
// so a shape stays where it was drawn when the selection is resized.
struct Shape {
    enum Kind { Pen, Arrow, Rect, Text, Pixelate };
    Kind kind = Pen;
    QColor color;
    qreal width = 4;
    QList<QPointF> points; // Pen: the path; others: [start, end]; Text: [anchor]
    QString text;

    QRectF bounds() const;
};

// Returns the frozen desktop pixels under a global rectangle (for pixelate).
using PixelSource = std::function<QImage(const QRectF &global)>;

// Paints shapes with a painter whose coordinate system is global logical.
void paintShapes(QPainter &p, const QList<Shape> &shapes, const PixelSource &pixels);
qreal textPixelSize(qreal width);

// Shows the annotations of a session on one monitor. The item only covers the
// part of the selection on its monitor, so redraws stay small.
class AnnotationLayer : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Session *session READ session WRITE setSession NOTIFY sessionChanged)
    // Global logical position of this item's top-left corner.
    Q_PROPERTY(QPointF origin READ origin WRITE setOrigin NOTIFY originChanged)

public:
    explicit AnnotationLayer(QQuickItem *parent = nullptr);

    Session *session() const { return m_session; }
    void setSession(Session *s);
    QPointF origin() const { return m_origin; }
    void setOrigin(const QPointF &o);

    void paint(QPainter *painter) override;

Q_SIGNALS:
    void sessionChanged();
    void originChanged();

private:
    Session *m_session = nullptr;
    QPointF m_origin;
};
