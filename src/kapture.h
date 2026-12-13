#pragma once

#include "grabber.h"
#include "session.h"

#include <QHash>
#include <QDBusContext>
#include <QObject>
#include <QPointer>
#include <QQmlEngine>

#include <functional>

class Config;
class Overlay;
class QAction;
class QQuickWindow;
class Screencast;
class WindowList;

// The resident Kapture process: owns the global shortcuts, the pre-created
// overlays and the D-Bus interface that `kapture --<mode>` and the launcher use.
// Idle, it only waits for events.
class Kapture : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "de.labystudio.kapture")
public:
    explicit Kapture(QObject *parent = nullptr);
    ~Kapture() override;

    Config *config() const { return m_config; }
    WindowList *windows() const { return m_windows; }
    Screencast *screencast();

    void copyImage(const QImage &image);
    void saveImage(const QImage &image);
    void saveImageAs(const QImage &image);
    // Shows the save dialog for a finished recording; done() runs when it closes.
    void saveRecording(const QString &tempFile, QObject *context, std::function<void()> done);
    void notifyError(const QString &message);
    // page: index of the page to show (2 = Recording), -1 keeps the current one.
    QQuickWindow *openSettings(int page = -1);
    QString shortcutText(const QString &action) const;

public Q_SLOTS:
    Q_SCRIPTABLE void Region();
    Q_SCRIPTABLE void FullScreen();
    Q_SCRIPTABLE void ActiveWindow();
    Q_SCRIPTABLE void WindowUnderCursor();
    Q_SCRIPTABLE void ToggleRecording();
    Q_SCRIPTABLE void TogglePause();
    Q_SCRIPTABLE void Settings();
    Q_SCRIPTABLE void Cancel();
    Q_SCRIPTABLE void Quit();
#ifdef KAPTURE_TEST_HOOKS
    // Development builds only (cmake -DKAPTURE_TEST_HOOKS=ON). These let any
    // program on the session bus drive the overlay and save captures, which
    // would bypass KWin's screenshot permission, so release builds lack them.
    // For scripted tests: select a global rectangle, then run a session action
    // (copy, save, record, start/stop recording, pause); saveTo skips the
    // recording save dialog.
    Q_SCRIPTABLE void TestSelect(int x, int y, int w, int h);
    Q_SCRIPTABLE void TestAction(const QString &action);
    Q_SCRIPTABLE void TestPick(int x, int y);
    // kind: press, move, release, key (x = Qt key code, y = modifiers)
    Q_SCRIPTABLE void TestClick(int x, int y);
    Q_SCRIPTABLE void TestInput(const QString &kind, int x, int y);
    Q_SCRIPTABLE void TestTool(const QString &tool);
    Q_SCRIPTABLE void TestSaveTo(const QString &path);
#endif

private:
    void capture(Session::Start start, bool record);
    void endSession();
    void addScreen(QScreen *screen);
    void removeScreen(QScreen *screen);
    void setupShortcuts();
    void loadCaptureExclusion();
    void recoverRecordings();
    void notifySaved(const QString &path, const QImage &thumbnail);
    // Moves an unsaved recording to the cache; returns where it went or "".
    QString keepUnsaved(const QString &tempFile);

    Config *m_config;
    WindowList *m_windows;
    Screencast *m_screencast = nullptr;
    Grabber m_grabber;
    QQmlEngine m_engine;
    QHash<QScreen *, Overlay *> m_overlays;
    QPointer<Session> m_session;
    QPointer<QQuickWindow> m_settings;
    QHash<QString, QAction *> m_actions;
    bool m_capturing = false;
    QString m_kwinScript;
#ifdef KAPTURE_TEST_HOOKS
    QString m_testSaveTo;
#endif
};
