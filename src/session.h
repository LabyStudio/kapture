#pragma once

#include "annotations.h"
#include "grabber.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QRectF>
#include <QTimer>
#include <QtQmlIntegration/qqmlintegration.h>

class Kapture;
class Recorder;
class QScreen;

// One use of the overlay, from the hotkey until it closes: the frozen desktop,
// the selection (a region or an attached window), annotations, and recording.
// Everything is in global logical coordinates; each monitor's Overlay shows
// its part of it.
class Session : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("created by Kapture")

    Q_PROPERTY(Mode mode READ mode NOTIFY modeChanged)
    Q_PROPERTY(bool frozen READ frozen NOTIFY modeChanged)
    Q_PROPERTY(bool recordingMode READ recordingMode NOTIFY modeChanged)
    Q_PROPERTY(QRectF selection READ selection NOTIFY selectionChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    Q_PROPERTY(bool attached READ attached NOTIFY selectionChanged)
    Q_PROPERTY(bool adjustable READ adjustable NOTIFY selectionChanged)
    Q_PROPERTY(QRectF hoverRect READ hoverRect NOTIFY hoverChanged)
    Q_PROPERTY(bool dragging READ dragging NOTIFY draggingChanged)
    Q_PROPERTY(QRectF toolbarRect READ toolbarRect NOTIFY toolbarChanged)
    Q_PROPERTY(bool toolbarInside READ toolbarInside NOTIFY toolbarChanged)
    Q_PROPERTY(QSizeF toolbarSize READ toolbarSize WRITE setToolbarSize NOTIFY toolbarChanged)
    Q_PROPERTY(QString tool READ tool WRITE setTool NOTIFY toolChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY annotationsChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY annotationsChanged)
    Q_PROPERTY(int cursorShape READ cursorShape NOTIFY cursorShapeChanged)
    Q_PROPERTY(bool textEditing READ textEditing NOTIFY textEditingChanged)
    Q_PROPERTY(QPointF textPos READ textPos NOTIFY textEditingChanged)
    Q_PROPERTY(QString elapsed READ elapsed NOTIFY elapsedChanged)
    // While a GIF or WebP is made from the finished recording: 0..1, else -1.
    Q_PROPERTY(qreal convertProgress READ convertProgress NOTIFY convertProgressChanged)
    Q_PROPERTY(QString sizeText READ sizeText NOTIFY selectionChanged)
    // True while the Settings window is open over a frozen screenshot: the
    // overlay steps aside and comes back unchanged when the window closes.
    Q_PROPERTY(bool suspended READ suspended NOTIFY suspendedChanged)
    // Global rect of an open drop-down list of the toolbar (empty if none):
    // while recording it must take clicks like the toolbar does.
    Q_PROPERTY(QRectF menuRect READ menuRect WRITE setMenuRect NOTIFY menuRectChanged)
    // The knob to move a region while recording (inside is click-through).
    Q_PROPERTY(QRectF gripRect READ gripRect NOTIFY toolbarChanged)
    // The monitor holding most of the selection (size label, knob, controls).
    Q_PROPERTY(QRectF selectionScreen READ mainScreen NOTIFY selectionChanged)

public:
    enum Mode {
        Picking, // frozen, nothing selected yet
        Editing, // frozen, selection made: adjust, annotate, copy/save
        RecordReady, // live desktop, selection shown, waiting for Start
        Recording,
        Paused,
        Finishing, // encoder flushing / save dialog open
    };
    Q_ENUM(Mode)

    enum Start { StartRegion, StartScreen, StartActiveWindow, StartWindowUnderCursor };

    Session(Kapture *kapture, const Grabber::Images &images, QObject *parent = nullptr);
    ~Session() override;

    // Initial selection for the non-region hotkeys; recordAfterPick goes
    // straight to recording mode once a selection exists.
    void begin(Start start, bool recordAfterPick);

    Mode mode() const { return m_mode; }
    bool frozen() const { return m_mode == Picking || m_mode == Editing; }
    bool recordingMode() const { return !frozen(); }
    QRectF selection() const { return m_selection; }
    bool hasSelection() const { return !m_selection.isEmpty(); }
    bool attached() const { return !m_window.isEmpty(); }
    bool adjustable() const;
    QRectF hoverRect() const { return m_hover; }
    bool dragging() const { return m_gesture == Creating || m_gesture == Moving || m_gesture == Resizing; }
    QRectF toolbarRect() const { return m_toolbarRect; }
    bool toolbarInside() const { return m_toolbarInside; }
    QSizeF toolbarSize() const { return m_toolbarSize; }
    void setToolbarSize(const QSizeF &s);
    QString tool() const { return m_tool; }
    void setTool(const QString &t);
    bool canUndo() const { return !m_shapes.isEmpty() && !m_drawing; }
    bool canRedo() const { return !m_redo.isEmpty(); }
    int cursorShape() const { return m_cursor; }
    bool textEditing() const { return m_textEditing; }
    QPointF textPos() const { return m_textPos; }
    QString elapsed() const;
    qreal convertProgress() const { return m_convertProgress; }
    QString sizeText() const;
    bool suspended() const { return m_suspended; }
    void setSuspended(bool suspended);
    QRectF menuRect() const { return m_menuRect; }
    void setMenuRect(const QRectF &r) { if (r != m_menuRect) { m_menuRect = r; Q_EMIT menuRectChanged(); } }
    QRectF gripRect() const { return m_gripRect; }
    QRectF mainScreen() const;

    const QList<Shape> &shapes() const { return m_shapes; }
    const Grabber::Images &images() const { return m_images; }
    QImage frozenPixels(const QRectF &global) const;
    QImage render() const;

    // Pointer input from the overlays, in global logical coordinates.
    Q_INVOKABLE void press(const QPointF &pos, int button, int modifiers);
    Q_INVOKABLE void move(const QPointF &pos);
    Q_INVOKABLE void release(const QPointF &pos);
    Q_INVOKABLE void doubleClick(const QPointF &pos);
    Q_INVOKABLE void hover(const QPointF &pos);
    Q_INVOKABLE void pressMove(const QPointF &pos); // the move knob
    Q_INVOKABLE bool key(int key, int modifiers);

    Q_INVOKABLE void copy(); // copy to clipboard and close
    Q_INVOKABLE void save(); // save to the screenshot folder and close
    Q_INVOKABLE void saveAs();
    Q_INVOKABLE void cancel(); // close, nothing copied
    Q_INVOKABLE void escape(); // copy if something is selected, then close
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void commitText(const QString &text);
    Q_INVOKABLE void cancelText();
    Q_INVOKABLE void record(); // switch to recording mode
    Q_INVOKABLE void toggleRecording(); // start or stop
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void retryRecording(); // discard the running take or its conversion, back to Start
    Q_INVOKABLE void openSettings();
    Q_INVOKABLE QString shortcutText(const QString &action) const;
    void testSelect(const QRectF &r);
    void testPick(const QPointF &p);

Q_SIGNALS:
    void modeChanged();
    void selectionChanged();
    void hoverChanged();
    void draggingChanged();
    void toolbarChanged();
    void toolChanged();
    void annotationsChanged();
    void cursorShapeChanged();
    void textEditingChanged();
    void elapsedChanged();
    void convertProgressChanged();
    void suspendedChanged();
    void menuRectChanged();
    void finished();

private:
    enum Gesture { None, PickPending, Creating, Moving, Resizing, Drawing };
    enum Handle { NoHandle = 0, Left = 1, Right = 2, Top = 4, Bottom = 8 };

    void setMode(Mode m);
    void setSelection(const QRectF &r, const QByteArray &window = {});
    void setGesture(Gesture g);
    void selectAt(const QPointF &pos);
    int handleAt(const QPointF &pos) const;
    void updateCursor(const QPointF &pos);
    void updateToolbar();
    QRectF screenRectAt(const QPointF &pos) const;
    QRectF desktop() const;
    void close();
    void startRecording();
    void setConvertProgress(qreal progress);
    void recordingFinished(const QString &tempFile);

    Kapture *m_kapture;
    Grabber::Images m_images;
    Mode m_mode = Picking;
    QRectF m_selection;
    bool m_windowAsRegion = false;
    QByteArray m_window; // attached window uuid
    QRectF m_hover;
    bool m_recordAfterPick = false;

    Gesture m_gesture = None;
    QPointF m_pressPos;
    QRectF m_pressSelection;
    QByteArray m_pressWindow;
    int m_handle = NoHandle;

    QSizeF m_toolbarSize;
    QRectF m_toolbarRect;
    bool m_toolbarInside = false;
    QRectF m_gripRect;
    bool m_suspended = false;
    QRectF m_menuRect;

    QString m_tool;
    QList<Shape> m_shapes;
    QList<Shape> m_redo;
    bool m_drawing = false;
    bool m_textEditing = false;
    QPointF m_textPos;
    int m_cursor = Qt::CrossCursor;

    Recorder *m_recorder = nullptr;
    QTimer m_tick;
    QElapsedTimer m_clock;
    qint64 m_recorded = 0; // ms recorded before the current run (pauses)
    qreal m_convertProgress = -1;
    bool m_closed = false;
    bool m_closeAfterSave = false;
    bool m_discard = false; // the take being finished is thrown away (retry)
};
