#include "session.h"
#include "config.h"
#include "kapture.h"
#include "recorder.h"
#include "windows.h"

#include <QCursor>
#include <QFile>
#include <QQuickWindow>
#include <QGuiApplication>
#include <QPainter>
#include <QRegion>
#include <QScreen>

namespace
{
constexpr qreal kHandleTolerance = 9;
constexpr qreal kDragThreshold = 4;
constexpr qreal kToolbarGap = 10;

qreal scaleOf(const QImage &img, const QRectF &geometry)
{
    return geometry.width() > 0 ? img.width() / geometry.width() : 1.0;
}

QRectF snapped(const QRectF &r)
{
    const QRectF n = r.normalized();
    return QRectF(QPointF(qRound(n.left()), qRound(n.top())), QPointF(qRound(n.right()), qRound(n.bottom())));
}
}

Session::Session(Kapture *kapture, const Grabber::Images &images, QObject *parent)
    : QObject(parent)
    , m_kapture(kapture)
    , m_images(images)
{
    m_tick.setInterval(250);
    connect(&m_tick, &QTimer::timeout, this, &Session::elapsedChanged);

    // An attached window is followed while the desktop is live (recording).
    connect(kapture->windows(), &WindowList::geometryChanged, this, [this](const QByteArray &uuid, const QRect &g) {
        // (KWin's window stream follows the window by itself. Without its
        // frame the window is recorded as a fixed region, so the outline
        // stays on what is being recorded.)
        if (uuid == m_window && recordingMode() && !(m_windowAsRegion && (m_mode == Recording || m_mode == Paused)))
            setSelection(QRectF(g), m_window);
    });
    connect(kapture->windows(), &WindowList::windowGone, this, [this](const QByteArray &uuid) {
        if (uuid != m_window || !recordingMode())
            return;
        // The window closed. A window stream ends with it, so stop; a window
        // recorded as a region just keeps recording that area.
        if ((m_mode == Recording || m_mode == Paused) && !m_windowAsRegion)
            toggleRecording();
        m_window.clear();
        Q_EMIT selectionChanged();
    });
    // A monitor that goes away (unplugged, KVM, standby) takes its QScreen with
    // it: forget its frozen image before anything reads the dangling key.
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this](QScreen *screen) {
        m_images.remove(screen);
        Q_EMIT selectionChanged();
    });
}

Session::~Session()
{
    delete m_recorder;
}

void Session::begin(Start start, bool recordAfterPick)
{
    m_recordAfterPick = recordAfterPick;
    const QPointF cursor = QCursor::pos();
    switch (start) {
    case StartRegion:
        hover(cursor);
        return;
    case StartScreen:
        setSelection(screenRectAt(cursor));
        break;
    case StartActiveWindow:
        if (auto w = m_kapture->windows()->activeWindow())
            setSelection(QRectF(w->geometry), w->uuid);
        else
            setSelection(screenRectAt(cursor));
        break;
    case StartWindowUnderCursor:
        selectAt(cursor);
        break;
    }
    setMode(Editing);
    updateCursor(cursor);
    if (m_recordAfterPick)
        record();
}

bool Session::adjustable() const
{
    return hasSelection() && !attached() && (m_mode == Editing || m_mode == RecordReady);
}

void Session::setMode(Mode m)
{
    if (m_mode == m)
        return;
    m_mode = m;
    if (m == Recording)
        setSuspended(false); // started by shortcut while Settings is open: show the area
    // A window recorded as a fixed region: once the recording is over, the
    // frame catches up with wherever the window went meanwhile.
    if (m_windowAsRegion && m != Recording && m != Paused) {
        m_windowAsRegion = false;
        if (auto w = m_kapture->windows()->window(m_window))
            setSelection(QRectF(w->geometry), m_window);
    }
    if (m == Recording)
        m_tick.start();
    else
        m_tick.stop();
    Q_EMIT modeChanged();
    Q_EMIT selectionChanged(); // adjustable() depends on the mode
    updateToolbar();
}

void Session::setSelection(const QRectF &r, const QByteArray &window)
{
    const QRectF s = window.isEmpty() ? snapped(r) : r;
    if (s == m_selection && window == m_window)
        return;
    m_selection = s;
    m_window = window;
    Q_EMIT selectionChanged();
    updateToolbar();
}

void Session::setGesture(Gesture g)
{
    const bool was = dragging();
    m_gesture = g;
    if (was != dragging()) {
        Q_EMIT draggingChanged();
        updateToolbar();
    }
}

QRectF Session::desktop() const
{
    QRectF r;
    for (QScreen *s : QGuiApplication::screens())
        r |= QRectF(s->geometry());
    return r;
}

QRectF Session::screenRectAt(const QPointF &pos) const
{
    for (QScreen *s : QGuiApplication::screens()) {
        if (QRectF(s->geometry()).contains(pos))
            return QRectF(s->geometry());
    }
    return QRectF(QGuiApplication::primaryScreen()->geometry());
}

void Session::selectAt(const QPointF &pos)
{
    if (auto w = m_kapture->windows()->windowAt(pos.toPoint()))
        setSelection(QRectF(w->geometry), w->uuid);
    else
        setSelection(screenRectAt(pos));
}

int Session::handleAt(const QPointF &pos) const
{
    if (!adjustable())
        return NoHandle;
    const QRectF r = m_selection;
    const qreal t = kHandleTolerance;
    if (!r.adjusted(-t, -t, t, t).contains(pos))
        return NoHandle;
    int h = NoHandle;
    // Small selections: keep a grabbable inside area for moving.
    const qreal inner = qMin(t, qMin(r.width(), r.height()) / 4);
    if (pos.x() <= r.left() + inner)
        h |= Left;
    else if (pos.x() >= r.right() - inner)
        h |= Right;
    if (pos.y() <= r.top() + inner)
        h |= Top;
    else if (pos.y() >= r.bottom() - inner)
        h |= Bottom;
    return h;
}

void Session::updateCursor(const QPointF &pos)
{
    int shape = Qt::CrossCursor;
    if (m_mode == Editing || m_mode == RecordReady) {
        const int h = handleAt(pos);
        if (h == (Left | Top) || h == (Right | Bottom))
            shape = Qt::SizeFDiagCursor;
        else if (h == (Right | Top) || h == (Left | Bottom))
            shape = Qt::SizeBDiagCursor;
        else if (h & (Left | Right))
            shape = Qt::SizeHorCursor;
        else if (h & (Top | Bottom))
            shape = Qt::SizeVerCursor;
        else if (m_selection.contains(pos)) {
            if (m_mode == Editing && m_tool == QLatin1String("text"))
                shape = Qt::IBeamCursor;
            else if (m_mode == Editing && !m_tool.isEmpty())
                shape = Qt::CrossCursor;
            else if (adjustable())
                shape = Qt::SizeAllCursor;
            else
                shape = Qt::ArrowCursor;
        }
    } else if (recordingMode()) {
        shape = Qt::ArrowCursor;
    }
    if (shape != m_cursor) {
        m_cursor = shape;
        Q_EMIT cursorShapeChanged();
    }
}

void Session::setToolbarSize(const QSizeF &s)
{
    if (s == m_toolbarSize)
        return;
    m_toolbarSize = s;
    updateToolbar();
}

// The monitor holding most of the selection. The controls never move to
// another monitor: if they do not fit around the selection here, they go
// inside it.
QRectF Session::mainScreen() const
{
    QRectF best;
    qreal bestArea = -1;
    for (QScreen *s : QGuiApplication::screens()) {
        const QRectF g(s->geometry());
        const QRectF i = g & m_selection;
        const qreal area = i.width() * i.height();
        if (area > bestArea) {
            bestArea = area;
            best = g;
        }
    }
    return best;
}

void Session::updateToolbar()
{
    QRectF rect;
    QRectF grip;
    bool inside = false;
    const QSizeF ts = m_toolbarSize;
    if (hasSelection() && !ts.isEmpty() && !(dragging() && m_gesture != Drawing)) {
        const QRectF sel = m_selection;
        const QRectF screen = mainScreen();
        const QRectF visible = screen & sel;
        const qreal g = kToolbarGap;
        // Outside first: below, above, right, left; inside as a last resort.
        const QRectF below(sel.right() - ts.width(), sel.bottom() + g, ts.width(), ts.height());
        const QRectF above(sel.right() - ts.width(), sel.top() - g - ts.height(), ts.width(), ts.height());
        const QRectF right(sel.right() + g, sel.bottom() - ts.height(), ts.width(), ts.height());
        const QRectF left(sel.left() - g - ts.width(), sel.bottom() - ts.height(), ts.width(), ts.height());

        auto fit = [&](QRectF c, bool horizontalSlide) -> std::optional<QRectF> {
            if (horizontalSlide)
                c.moveLeft(qBound(screen.left(), c.left(), screen.right() - c.width()));
            else
                c.moveTop(qBound(screen.top(), c.top(), screen.bottom() - c.height()));
            if (screen.contains(c) && !c.intersects(sel))
                return c;
            return std::nullopt;
        };

        std::optional<QRectF> found;
        for (auto [c, h] : {std::pair{below, true}, std::pair{above, true}, std::pair{right, false}, std::pair{left, false}}) {
            if ((found = fit(c, h)))
                break;
        }
        if (found) {
            rect = *found;
        } else {
            inside = true;
            rect = QRectF(visible.right() - g - ts.width(), visible.bottom() - g - ts.height(), ts.width(), ts.height());
            rect.moveLeft(qMax(rect.left(), visible.left() + g));
            rect.moveTop(qMax(rect.top(), visible.top() + g));
        }

    }

    // Move knob: outside the right edge, vertically centred; else left,
    // above, below; inside the right edge as a last resort. Always there for a
    // region that can be moved (also while it is being dragged, so a drag
    // started on it keeps going); never for a window.
    if (adjustable() && m_gesture != Creating) {
        const QRectF sel = m_selection;
        const QRectF screen = mainScreen();
        const QRectF visible = screen & sel;
        const qreal d = 30, gap = 12;
        const QPointF c = visible.center();
        const QList<QRectF> candidates{
            QRectF(sel.right() + gap, c.y() - d / 2, d, d),
            QRectF(sel.left() - gap - d, c.y() - d / 2, d, d),
            QRectF(c.x() - d / 2, sel.top() - gap - d, d, d),
            QRectF(c.x() - d / 2, sel.bottom() + gap, d, d),
        };
        for (const QRectF &k : candidates) {
            if (screen.contains(k) && !k.intersects(rect) && !k.intersects(sel)) {
                grip = k;
                break;
            }
        }
        if (grip.isNull()) {
            grip = QRectF(visible.right() - gap - d, c.y() - d / 2, d, d);
            if (grip.intersects(rect))
                grip.moveBottom(rect.top() - gap);
        }
    }
    if (rect != m_toolbarRect || inside != m_toolbarInside || grip != m_gripRect) {
        m_toolbarRect = rect;
        m_toolbarInside = inside;
        m_gripRect = grip;
        Q_EMIT toolbarChanged();
    }
}

void Session::setSuspended(bool suspended)
{
    if (m_suspended == suspended)
        return;
    m_suspended = suspended;
    Q_EMIT suspendedChanged();
}

void Session::pressMove(const QPointF &pos)
{
    if (!adjustable())
        return;
    m_pressPos = pos;
    m_pressSelection = m_selection;
    setGesture(Moving);
}

void Session::setTool(const QString &t)
{
    const QString tool = (t == m_tool) ? QString() : t; // selecting the active tool toggles it off
    if (m_textEditing)
        cancelText();
    m_tool = tool;
    Q_EMIT toolChanged();
}

QString Session::elapsed() const
{
    qint64 ms = m_recorded + (m_mode == Recording ? m_clock.elapsed() : 0);
    const qint64 s = ms / 1000;
    return QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
}

QString Session::sizeText() const
{
    if (!hasSelection())
        return {};
    qreal scale = 1;
    for (auto it = m_images.cbegin(); it != m_images.cend(); ++it) {
        const QRectF g(it.key()->geometry());
        if (g.contains(m_selection.center()))
            scale = scaleOf(it.value(), g);
    }
    if (m_images.isEmpty()) {
        for (QScreen *s : QGuiApplication::screens())
            if (QRectF(s->geometry()).contains(m_selection.center()))
                scale = s->devicePixelRatio();
    }
    return QStringLiteral("%1 × %2").arg(qRound(m_selection.width() * scale)).arg(qRound(m_selection.height() * scale));
}

// ---------------------------------------------------------------- pointer

void Session::press(const QPointF &pos, int button, int modifiers)
{
    Q_UNUSED(modifiers)
    if (button == Qt::RightButton) {
        if (m_mode == Editing && m_gesture == None) {
            // Back to picking; keeps the overlay open for a new selection.
            setSelection({});
            setMode(Picking);
            hover(pos);
        } else if (m_mode == Picking) {
            cancel();
        }
        return;
    }
    if (button != Qt::LeftButton)
        return;

    m_pressPos = pos;
    m_pressSelection = m_selection;
    m_pressWindow = m_window;

    if (m_mode == Picking) {
        setGesture(PickPending);
        return;
    }
    if (m_mode != Editing && m_mode != RecordReady)
        return;

    if (m_mode == Editing && !m_tool.isEmpty() && m_selection.contains(pos)) {
        if (m_tool == QLatin1String("text")) {
            m_textPos = pos;
            m_textEditing = true;
            Q_EMIT textEditingChanged();
            return;
        }
        Shape s;
        s.kind = m_tool == QLatin1String("pen") ? Shape::Pen
            : m_tool == QLatin1String("arrow")  ? Shape::Arrow
            : m_tool == QLatin1String("rect")   ? Shape::Rect
                                                : Shape::Pixelate;
        s.color = m_kapture->config()->penColor();
        s.width = m_kapture->config()->penWidth();
        s.points = s.kind == Shape::Pen ? QList<QPointF>{pos} : QList<QPointF>{pos, pos};
        m_shapes.append(s);
        m_redo.clear();
        m_drawing = true;
        setGesture(Drawing);
        Q_EMIT annotationsChanged();
        return;
    }

    if ((m_handle = handleAt(pos)) != NoHandle) {
        setGesture(Resizing);
    } else if (adjustable() && m_selection.contains(pos)) {
        setGesture(Moving);
    } else if (m_mode == Editing && !m_selection.contains(pos)) {
        setGesture(PickPending); // a drag draws a new region; a click does nothing
    }
}

void Session::move(const QPointF &pos)
{
    const QRectF bounds = desktop();
    switch (m_gesture) {
    case None:
        hover(pos);
        return;
    case PickPending:
        if ((pos - m_pressPos).manhattanLength() < kDragThreshold)
            return;
        setGesture(Creating);
        if (m_mode == Editing)
            setMode(Picking);
        [[fallthrough]];
    case Creating: {
        const QPointF p(qBound(bounds.left(), pos.x(), bounds.right()), qBound(bounds.top(), pos.y(), bounds.bottom()));
        setSelection(QRectF(m_pressPos, p));
        return;
    }
    case Moving: {
        QRectF r = m_pressSelection.translated(pos - m_pressPos);
        r.moveLeft(qBound(bounds.left(), r.left(), bounds.right() - r.width()));
        r.moveTop(qBound(bounds.top(), r.top(), bounds.bottom() - r.height()));
        setSelection(r);
        return;
    }
    case Resizing: {
        QRectF r = m_pressSelection;
        const QPointF d = pos - m_pressPos;
        if (m_handle & Left)
            r.setLeft(r.left() + d.x());
        if (m_handle & Right)
            r.setRight(r.right() + d.x());
        if (m_handle & Top)
            r.setTop(r.top() + d.y());
        if (m_handle & Bottom)
            r.setBottom(r.bottom() + d.y());
        r = r.normalized() & bounds;
        if (r.width() >= 1 && r.height() >= 1)
            setSelection(r);
        return;
    }
    case Drawing: {
        Shape &s = m_shapes.last();
        if (s.kind == Shape::Pen) {
            if ((pos - s.points.last()).manhattanLength() < 1.5)
                return;
            s.points.append(pos);
        } else {
            s.points[1] = pos;
        }
        Q_EMIT annotationsChanged();
        return;
    }
    }
}

void Session::release(const QPointF &pos)
{
    const Gesture g = m_gesture;
    setGesture(None);
    switch (g) {
    case PickPending:
        // A plain click outside an existing selection does nothing: picking
        // another window is only for the first selection (right click starts over).
        if (m_mode == Picking)
            selectAt(pos);
        break;
    case Creating:
        if (m_selection.width() < 3 || m_selection.height() < 3) {
            if (m_pressSelection.isEmpty()) {
                selectAt(m_pressPos);
            } else {
                // Barely dragged from an existing selection: keep that one.
                setSelection(m_pressSelection, m_pressWindow);
                setMode(Editing);
            }
        }
        break;
    case Drawing: {
        m_drawing = false;
        const Shape &s = m_shapes.last();
        if (s.kind != Shape::Pen && (s.points[0] - s.points[1]).manhattanLength() < 3)
            m_shapes.removeLast();
        Q_EMIT annotationsChanged();
        break;
    }
    default:
        break;
    }
    if ((g == PickPending || g == Creating) && hasSelection()) {
        if (m_mode == Picking)
            setMode(Editing);
        if (m_recordAfterPick && m_mode == Editing)
            record();
    }
    updateToolbar();
    updateCursor(pos);
}

void Session::doubleClick(const QPointF &pos)
{
    if (m_mode == Editing && m_tool.isEmpty() && m_selection.contains(pos))
        copy();
}

void Session::hover(const QPointF &pos)
{
    if (m_mode == Picking && m_gesture == None) {
        QRectF r = screenRectAt(pos);
        if (auto w = m_kapture->windows()->windowAt(pos.toPoint()))
            r = QRectF(w->geometry);
        if (r != m_hover) {
            m_hover = r;
            Q_EMIT hoverChanged();
        }
    }
    updateCursor(pos);
}

// ---------------------------------------------------------------- keyboard

bool Session::key(int key, int modifiers)
{
    const bool ctrl = modifiers & Qt::ControlModifier;
    const bool shift = modifiers & Qt::ShiftModifier;
    if (key == Qt::Key_Escape) {
        escape();
        return true;
    }
    if (!frozen())
        return false;
    if ((key == Qt::Key_Return || key == Qt::Key_Enter) && hasSelection()) {
        copy();
        return true;
    }
    if (ctrl) {
        switch (key) {
        case Qt::Key_C:
            if (hasSelection())
                copy();
            return true;
        case Qt::Key_S:
            if (hasSelection())
                saveAs();
            return true;
        case Qt::Key_Z:
            shift ? redo() : undo();
            return true;
        case Qt::Key_Y:
            redo();
            return true;
        case Qt::Key_R:
            record();
            return true;
        case Qt::Key_Q:
        case Qt::Key_W:
            cancel();
            return true;
        }
        return false;
    }
    if (m_mode != Editing)
        return false;
    switch (key) {
    case Qt::Key_P:
        setTool(QStringLiteral("pen"));
        return true;
    case Qt::Key_A:
        setTool(QStringLiteral("arrow"));
        return true;
    case Qt::Key_R:
        setTool(QStringLiteral("rect"));
        return true;
    case Qt::Key_T:
        setTool(QStringLiteral("text"));
        return true;
    case Qt::Key_X:
        setTool(QStringLiteral("pixelate"));
        return true;
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Up:
    case Qt::Key_Down: {
        if (!adjustable())
            return true;
        const qreal dx = key == Qt::Key_Left ? -1 : key == Qt::Key_Right ? 1 : 0;
        const qreal dy = key == Qt::Key_Up ? -1 : key == Qt::Key_Down ? 1 : 0;
        QRectF r = m_selection;
        if (shift)
            r.setBottomRight(r.bottomRight() + QPointF(dx, dy)); // resize
        else
            r.translate(dx, dy);
        if (r.width() >= 1 && r.height() >= 1)
            setSelection(r & desktop());
        return true;
    }
    }
    return false;
}

// ---------------------------------------------------------------- actions

QImage Session::frozenPixels(const QRectF &global) const
{
    if (global.isEmpty())
        return {};
    qreal scale = 1;
    for (auto it = m_images.cbegin(); it != m_images.cend(); ++it) {
        const QRectF g(it.key()->geometry());
        if (g.intersects(global))
            scale = qMax(scale, scaleOf(it.value(), g));
    }
    const QSize size(qMax(1, qRound(global.width() * scale)), qMax(1, qRound(global.height() * scale)));

    // Fast path: inside one monitor at its native scale, a plain crop.
    for (auto it = m_images.cbegin(); it != m_images.cend(); ++it) {
        const QRectF g(it.key()->geometry());
        const qreal s = scaleOf(it.value(), g);
        if (g.contains(global) && qFuzzyCompare(s, scale)) {
            const QRect src(qRound((global.left() - g.left()) * s), qRound((global.top() - g.top()) * s), size.width(), size.height());
            QImage img = it.value().copy(src);
            if (!img.hasAlphaChannel())
                img.convertTo(QImage::Format_RGB32);
            else if (img.format() != QImage::Format_ARGB32_Premultiplied)
                img.convertTo(QImage::Format_ARGB32_Premultiplied);
            return img;
        }
    }

    // Fully covered by monitors: opaque; otherwise the gaps stay transparent.
    QRegion covered;
    for (auto it = m_images.cbegin(); it != m_images.cend(); ++it)
        covered += it.key()->geometry();
    const bool opaque = QRegion(global.toAlignedRect()).subtracted(covered).isEmpty();
    QImage out(size, opaque ? QImage::Format_RGB32 : QImage::Format_ARGB32_Premultiplied);
    out.fill(opaque ? Qt::black : Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    for (auto it = m_images.cbegin(); it != m_images.cend(); ++it) {
        const QRectF g(it.key()->geometry());
        const QRectF inter = g & global;
        if (inter.isEmpty())
            continue;
        const qreal s = scaleOf(it.value(), g);
        const QRectF src((inter.topLeft() - g.topLeft()) * s, inter.size() * s);
        const QRectF dst((inter.topLeft() - global.topLeft()) * scale, inter.size() * scale);
        p.drawImage(dst, it.value(), src);
    }
    return out;
}

QImage Session::render() const
{
    QImage img = frozenPixels(m_selection);
    if (img.isNull() || m_shapes.isEmpty())
        return img;
    QPainter p(&img);
    const qreal scale = img.width() / m_selection.width();
    p.scale(scale, scale);
    p.translate(-m_selection.topLeft());
    p.setClipRect(m_selection);
    paintShapes(p, m_shapes, [this](const QRectF &r) { return frozenPixels(r); });
    return img;
}

void Session::copy()
{
    if (!frozen() || !hasSelection())
        return;
    m_kapture->copyImage(render());
    close();
}

void Session::save()
{
    if (!frozen() || !hasSelection())
        return;
    const QImage img = render();
    if (m_kapture->config()->copyOnSave())
        m_kapture->copyImage(img);
    m_kapture->saveImage(img);
    close();
}

void Session::saveAs()
{
    if (!frozen() || !hasSelection())
        return;
    const QImage img = render();
    if (m_kapture->config()->copyOnSave())
        m_kapture->copyImage(img);
    close();
    m_kapture->saveImageAs(img);
}

void Session::escape()
{
    if (m_textEditing) {
        cancelText();
        return;
    }
    if (m_mode == Editing && hasSelection())
        copy();
    else if (frozen() || m_mode == RecordReady)
        cancel();
}

void Session::cancel()
{
    if (m_mode == Recording || m_mode == Paused) {
        // Closing during a recording: finish it, offer to save, then close.
        m_closeAfterSave = true;
        toggleRecording();
        return;
    }
    if (m_mode == Finishing) {
        m_closeAfterSave = true;
        return;
    }
    close();
}

void Session::close()
{
    if (m_closed)
        return;
    m_closed = true;
    m_tick.stop();
    Q_EMIT finished();
}

void Session::undo()
{
    if (m_shapes.isEmpty() || m_drawing)
        return;
    m_redo.append(m_shapes.takeLast());
    Q_EMIT annotationsChanged();
}

void Session::redo()
{
    if (m_redo.isEmpty())
        return;
    m_shapes.append(m_redo.takeLast());
    Q_EMIT annotationsChanged();
}

void Session::commitText(const QString &text)
{
    if (!m_textEditing)
        return;
    m_textEditing = false;
    if (!text.trimmed().isEmpty()) {
        Shape s;
        s.kind = Shape::Text;
        s.color = m_kapture->config()->penColor();
        s.width = m_kapture->config()->penWidth();
        s.points = {m_textPos};
        s.text = text;
        m_shapes.append(s);
        m_redo.clear();
        Q_EMIT annotationsChanged();
    }
    Q_EMIT textEditingChanged();
}

void Session::cancelText()
{
    if (!m_textEditing)
        return;
    m_textEditing = false;
    Q_EMIT textEditingChanged();
}

void Session::openSettings()
{
    // From the recording bar, straight to the Recording page.
    QQuickWindow *settings = m_kapture->openSettings(frozen() ? -1 : 2);
    if (!settings || m_mode == Recording || m_mode == Paused)
        return; // a running recording keeps its outline and controls visible
    // Step aside while Settings is open (the frozen overlay would cover it)
    // and come back with the same picture and selection afterwards.
    setSuspended(true);
    connect(settings, &QWindow::visibleChanged, this, [this](bool visible) {
        if (!visible)
            setSuspended(false);
    }, Qt::SingleShotConnection);
}

QString Session::shortcutText(const QString &action) const
{
    return m_kapture->shortcutText(action);
}

void Session::testSelect(const QRectF &r)
{
    setSelection(r);
    if (m_mode == Picking)
        setMode(Editing);
}

void Session::testPick(const QPointF &p)
{
    selectAt(p);
    if (m_mode == Picking)
        setMode(Editing);
}

// ---------------------------------------------------------------- recording

void Session::record()
{
    if (!hasSelection() || recordingMode())
        return;
    cancelText();
    m_tool.clear();
    Q_EMIT toolChanged();
    // Annotations belong to the screenshot; a recording shows the live desktop.
    m_images.clear();
    setMode(RecordReady);
}

void Session::toggleRecording()
{
    switch (m_mode) {
    case Picking:
    case Editing:
        record();
        break;
    case RecordReady:
        startRecording();
        break;
    case Recording:
    case Paused:
        if (m_mode == Recording)
            m_recorded += m_clock.elapsed();
        setMode(Finishing);
        m_recorder->stop();
        break;
    case Finishing:
        break;
    }
}

void Session::togglePause()
{
    if (m_mode == Recording) {
        m_recorded += m_clock.elapsed();
        m_recorder->pause();
        setMode(Paused);
        Q_EMIT elapsedChanged();
    } else if (m_mode == Paused) {
        m_clock.restart();
        m_recorder->resume();
        setMode(Recording);
    }
}

// Stops the running take and throws it away: no save dialog, the area stays
// ready for the next take with the same format, frame rate and sound.
void Session::retryRecording()
{
    if (m_mode == Finishing && m_recorder && m_recorder->converting()) {
        m_recorder->cancelConversion();
        setConvertProgress(-1);
        m_recorded = 0;
        Q_EMIT elapsedChanged();
        if (m_closeAfterSave)
            close();
        else
            setMode(RecordReady);
        return;
    }
    if (m_mode != Recording && m_mode != Paused)
        return;
    m_discard = true;
    setMode(Finishing);
    m_recorder->discard();
}

void Session::setConvertProgress(qreal progress)
{
    if (progress == m_convertProgress)
        return;
    m_convertProgress = progress;
    Q_EMIT convertProgressChanged();
}

void Session::startRecording()
{
    delete m_recorder;
    m_discard = false;
    m_recorder = new Recorder(m_kapture->config(), m_kapture->screencast(), this);
    connect(m_recorder, &Recorder::failed, this, [this](const QString &error) {
        if (!error.isEmpty())
            m_kapture->notifyError(error);
        m_recorded = 0;
        m_discard = false;
        if (m_closeAfterSave)
            close(); // the close button was pressed: nothing to save, so just close
        else
            setMode(RecordReady);
    });
    connect(m_recorder, &Recorder::finished, this, &Session::recordingFinished);
    connect(m_recorder, &Recorder::convertProgress, this, &Session::setConvertProgress);

    m_recorded = 0;
    m_clock.start();
    setMode(Recording);
    Q_EMIT elapsedChanged();

    // KWin's window stream always includes the title bar and borders; without
    // them the window's contents are recorded as a region.
    m_windowAsRegion = attached() && !m_kapture->windows()->includeFrame();
    if (attached() && !m_windowAsRegion) {
        m_recorder->startWindow(QString::fromLatin1(m_window));
    } else {
        // Record in native pixels of the sharpest monitor the region touches.
        qreal scale = 1;
        for (QScreen *s : QGuiApplication::screens()) {
            if (QRectF(s->geometry()).intersects(m_selection))
                scale = qMax(scale, s->devicePixelRatio());
        }
        m_recorder->startRegion(m_selection.toRect(), scale);
    }
}

void Session::recordingFinished(const QString &tempFile)
{
    setConvertProgress(-1);
    if (m_discard) {
        m_discard = false;
        QFile::remove(tempFile);
        m_recorded = 0;
        Q_EMIT elapsedChanged();
        setMode(RecordReady);
        return;
    }
    // The area and its toolbar step aside while the save dialog is open.
    setSuspended(true);
    m_kapture->saveRecording(tempFile, this, [this]() {
        setSuspended(false);
        m_recorded = 0;
        Q_EMIT elapsedChanged();
        if (m_closeAfterSave)
            close();
        else
            setMode(RecordReady);
    });
}
