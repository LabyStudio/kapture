#include "annotations.h"
#include "session.h"

#include <QFont>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

QRectF Shape::bounds() const
{
    if (points.isEmpty())
        return {};
    qreal x0 = points[0].x(), x1 = x0, y0 = points[0].y(), y1 = y0;
    for (const QPointF &p : points) {
        x0 = qMin(x0, p.x());
        x1 = qMax(x1, p.x());
        y0 = qMin(y0, p.y());
        y1 = qMax(y1, p.y());
    }
    return QRectF(QPointF(x0, y0), QPointF(x1, y1));
}

qreal textPixelSize(qreal width)
{
    return 10 + width * 3.5;
}

namespace
{
void paintPen(QPainter &p, const Shape &s)
{
    QPen pen(s.color, s.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    if (s.points.size() == 1) {
        p.drawPoint(s.points[0]);
        return;
    }
    // Smooth the stroke through the midpoints of the samples.
    QPainterPath path(s.points[0]);
    for (int i = 1; i + 1 < s.points.size(); ++i) {
        const QPointF mid = (s.points[i] + s.points[i + 1]) / 2;
        path.quadTo(s.points[i], mid);
    }
    path.lineTo(s.points.last());
    p.drawPath(path);
}

void paintArrow(QPainter &p, const Shape &s)
{
    const QPointF a = s.points[0], b = s.points.last();
    const QLineF line(a, b);
    if (line.length() < 1)
        return;
    const qreal head = qMin(line.length() * 0.6, 10 + s.width * 3.5);
    const qreal angle = qDegreesToRadians(line.angle());
    const qreal spread = qDegreesToRadians(28.0);
    // Qt's angle is counter-clockwise with y down, hence the sign flips.
    const QPointF left = b - QPointF(qCos(angle - spread) * head, -qSin(angle - spread) * head);
    const QPointF right = b - QPointF(qCos(angle + spread) * head, -qSin(angle + spread) * head);
    const QPointF base = (left + right) / 2;

    p.setPen(QPen(s.color, s.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawLine(a, base);
    p.setPen(QPen(s.color, 1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(s.color);
    p.drawPolygon(QPolygonF{b, left, right});
}

void paintRect(QPainter &p, const Shape &s)
{
    p.setPen(QPen(s.color, s.width, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    p.setBrush(Qt::NoBrush);
    p.drawRect(QRectF(s.points[0], s.points.last()).normalized());
}

void paintText(QPainter &p, const Shape &s)
{
    QFont f = p.font();
    f.setPixelSize(qRound(textPixelSize(s.width)));
    f.setBold(true);
    p.setFont(f);
    // A thin dark halo keeps light text readable on light backgrounds.
    const QColor halo = s.color.lightnessF() > 0.6 ? QColor(0, 0, 0, 160) : QColor(255, 255, 255, 160);
    const QRectF box(s.points[0], QSizeF(100000, 100000));
    p.setPen(halo);
    for (const QPointF d : {QPointF(-1, 0), QPointF(1, 0), QPointF(0, -1), QPointF(0, 1)})
        p.drawText(box.translated(d), Qt::AlignLeft | Qt::AlignTop, s.text);
    p.setPen(s.color);
    p.drawText(box, Qt::AlignLeft | Qt::AlignTop, s.text);
}

void paintPixelate(QPainter &p, const Shape &s, const PixelSource &pixels)
{
    const QRectF r = QRectF(s.points[0], s.points.last()).normalized();
    if (r.width() < 2 || r.height() < 2 || !pixels)
        return;
    const QImage src = pixels(r);
    if (src.isNull())
        return;
    const qreal block = 10 * src.width() / r.width(); // ~10 logical px per block
    const QSize small(qMax(1, qRound(src.width() / block)), qMax(1, qRound(src.height() / block)));
    const QImage tiny = src.scaled(small, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const bool smooth = p.testRenderHint(QPainter::SmoothPixmapTransform);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.drawImage(r, tiny);
    p.setRenderHint(QPainter::SmoothPixmapTransform, smooth);
}
}

void paintShapes(QPainter &p, const QList<Shape> &shapes, const PixelSource &pixels)
{
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    // Pixelation first, so drawings on top of it stay visible.
    for (const Shape &s : shapes) {
        if (s.kind == Shape::Pixelate && !s.points.isEmpty())
            paintPixelate(p, s, pixels);
    }
    for (const Shape &s : shapes) {
        if (s.points.isEmpty())
            continue;
        p.save();
        switch (s.kind) {
        case Shape::Pen:
            paintPen(p, s);
            break;
        case Shape::Arrow:
            paintArrow(p, s);
            break;
        case Shape::Rect:
            paintRect(p, s);
            break;
        case Shape::Text:
            paintText(p, s);
            break;
        case Shape::Pixelate:
            break;
        }
        p.restore();
    }
}

AnnotationLayer::AnnotationLayer(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
}

void AnnotationLayer::setSession(Session *s)
{
    if (m_session == s)
        return;
    if (m_session)
        disconnect(m_session, nullptr, this, nullptr);
    m_session = s;
    if (m_session)
        connect(m_session, &Session::annotationsChanged, this, [this]() { update(); });
    update();
    Q_EMIT sessionChanged();
}

void AnnotationLayer::setOrigin(const QPointF &o)
{
    if (m_origin == o)
        return;
    m_origin = o;
    update();
    Q_EMIT originChanged();
}

void AnnotationLayer::paint(QPainter *painter)
{
    if (!m_session)
        return;
    const auto &shapes = m_session->shapes();
    if (shapes.isEmpty())
        return;
    painter->translate(-m_origin);
    Session *s = m_session;
    paintShapes(*painter, shapes, [s](const QRectF &r) { return s->frozenPixels(r); });
}
