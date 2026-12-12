#include "kapture.h"
#include "audiodevices.h"
#include "config.h"
#include "overlay.h"
#include "screencast.h"
#include "windows.h"

#include <KGlobalAccel>
#include <KNotification>

#include <QMouseEvent>
#include <QPalette>
#include <QTimer>
#include <QAction>
#include <QElapsedTimer>
#include <QLoggingCategory>
#include <QClipboard>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageWriter>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickWindow>
#include <QScreen>
#include <QStandardPaths>
#include <QThreadPool>
#include <QUrl>

Q_LOGGING_CATEGORY(lcKapture, "kapture", QtInfoMsg)

namespace
{
const QString kScriptName = QStringLiteral("kapture-exclude-from-capture");

bool writeImage(const QImage &image, const QString &path)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QImageWriter writer(path);
    const QByteArray fmt = writer.format().toLower();
    if (fmt == "png")
        writer.setQuality(80); // low zlib level: several times faster, slightly bigger
    else if (fmt == "jpg" || fmt == "jpeg" || fmt == "webp")
        writer.setQuality(92);
    if (fmt == "jpg" || fmt == "jpeg")
        return writer.write(image.convertToFormat(QImage::Format_RGB32));
    return writer.write(image);
}

QDBusMessage kwinScripting(const QString &method)
{
    return QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/Scripting"),
                                          QStringLiteral("org.kde.kwin.Scripting"), method);
}
}

Kapture::Kapture(QObject *parent)
    : QObject(parent)
    , m_config(new Config(this))
    , m_windows(new WindowList(this))
{
    m_engine.rootContext()->setContextProperty(QStringLiteral("config"), m_config);
    m_windows->setIncludeFrame(m_config->windowFrame());
    connect(m_config, &Config::changed, this, [this]() {
        m_windows->setIncludeFrame(m_config->windowFrame());
    });
    // The accent colour of a focused window, fixed: while recording the
    // overlay loses focus with every click elsewhere, and the colour scheme's
    // unfocused selection colour (dark blue in Breeze) looks like a glitch.
    const auto updateAccent = [this]() {
        m_engine.rootContext()->setContextProperty(QStringLiteral("systemAccent"),
                                                   QGuiApplication::palette().color(QPalette::Active, QPalette::Highlight));
    };
    updateAccent();
    connect(qGuiApp, &QGuiApplication::paletteChanged, this, updateAccent);

    for (QScreen *s : QGuiApplication::screens())
        addScreen(s);
    connect(qApp, &QGuiApplication::screenAdded, this, &Kapture::addScreen);
    connect(qApp, &QGuiApplication::screenRemoved, this, &Kapture::removeScreen);

    m_screencast = new Screencast();
    m_screencast->setParent(this);

    setupShortcuts();
    loadCaptureExclusion();
}

Kapture::~Kapture()
{
    QDBusMessage unload = kwinScripting(QStringLiteral("unloadScript"));
    unload << kScriptName;
    QDBusConnection::sessionBus().call(unload, QDBus::Block, 500);
    if (!m_kwinScript.isEmpty())
        QFile::remove(m_kwinScript);
    qDeleteAll(m_overlays);
}

Screencast *Kapture::screencast()
{
    return m_screencast;
}

void Kapture::addScreen(QScreen *screen)
{
    if (!m_overlays.contains(screen))
        m_overlays.insert(screen, new Overlay(screen, &m_engine));
}

void Kapture::removeScreen(QScreen *screen)
{
    delete m_overlays.take(screen);
}

// Kapture's own windows (the overlays) must never end up in a recording, also
// when the toolbar has to sit inside the recorded area. KWin can leave
// windows out of captures; a tiny KWin script sets that flag on every window
// of this process. It only reacts to windows being added.
void Kapture::loadCaptureExclusion()
{
    if (qEnvironmentVariableIntValue("KAPTURE_NO_CAPTURE_EXCLUSION") == 1)
        return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    m_kwinScript = dir + QStringLiteral("/kapture-exclude.js");
    QFile f(m_kwinScript);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    f.write(QStringLiteral("const pid = %1;\n"
                           "function apply(w) { if (w && w.pid === pid) w.excludeFromCapture = true; }\n"
                           "workspace.stackingOrder.forEach(apply);\n"
                           "workspace.windowAdded.connect(apply);\n")
                .arg(QCoreApplication::applicationPid())
                .toUtf8());
    f.close();

    auto bus = QDBusConnection::sessionBus();
    QDBusMessage unload = kwinScripting(QStringLiteral("unloadScript"));
    unload << kScriptName;
    bus.call(unload, QDBus::Block, 500);

    QDBusMessage load = kwinScripting(QStringLiteral("loadScript"));
    load << m_kwinScript << kScriptName;
    const QDBusMessage reply = bus.call(load, QDBus::Block, 1000);
    const int id = reply.arguments().value(0).toInt();
    if (reply.type() != QDBusMessage::ReplyMessage || id < 0) {
        qWarning("kapture: could not load the KWin script that hides the overlay from recordings");
        return;
    }
    bus.call(QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/Scripting/Script%1").arg(id),
                                            QStringLiteral("org.kde.kwin.Script"), QStringLiteral("run")),
             QDBus::NoBlock);
}

// ---------------------------------------------------------------- shortcuts

void Kapture::setupShortcuts()
{
    auto add = [this](const char *id, const QString &text, const QList<QKeySequence> &keys, void (Kapture::*slot)()) {
        auto *a = new QAction(text, this);
        a->setObjectName(QLatin1String(id));
        a->setProperty("componentName", QStringLiteral("kapture"));
        a->setProperty("componentDisplayName", QStringLiteral("Kapture"));
        KGlobalAccel::self()->setDefaultShortcut(a, keys);
        KGlobalAccel::self()->setShortcut(a, keys); // keeps the user's own choice if there is one
        connect(a, &QAction::triggered, this, slot);
        m_actions.insert(QLatin1String(id), a);
    };
    add("region", QStringLiteral("Capture a region or window"), {Qt::Key_Print, Qt::META | Qt::SHIFT | Qt::Key_S, Qt::META | Qt::SHIFT | Qt::Key_Print},
        &Kapture::Region);
    add("fullscreen", QStringLiteral("Capture the screen under the cursor"), {Qt::SHIFT | Qt::Key_Print}, &Kapture::FullScreen);
    add("activewindow", QStringLiteral("Capture the active window"), {Qt::META | Qt::Key_Print}, &Kapture::ActiveWindow);
    add("windowundercursor", QStringLiteral("Capture the window under the cursor"), {Qt::META | Qt::CTRL | Qt::Key_Print},
        &Kapture::WindowUnderCursor);
    add("record", QStringLiteral("Start or stop recording"), {Qt::META | Qt::SHIFT | Qt::Key_R, Qt::META | Qt::Key_R},
        &Kapture::ToggleRecording);
    add("pause", QStringLiteral("Pause or resume recording"), {Qt::META | Qt::SHIFT | Qt::Key_P}, &Kapture::TogglePause);
}

QString Kapture::shortcutText(const QString &action) const
{
    QAction *a = m_actions.value(action);
    if (!a)
        return {};
    const auto keys = KGlobalAccel::self()->shortcut(a);
    return keys.isEmpty() ? QString() : keys.first().toString(QKeySequence::NativeText);
}

// ---------------------------------------------------------------- capture

void Kapture::Region()
{
    capture(Session::StartRegion, false);
}

void Kapture::FullScreen()
{
    capture(Session::StartScreen, false);
}

void Kapture::ActiveWindow()
{
    capture(Session::StartActiveWindow, false);
}

void Kapture::WindowUnderCursor()
{
    capture(Session::StartWindowUnderCursor, false);
}

void Kapture::ToggleRecording()
{
    if (m_session)
        m_session->toggleRecording();
    else
        capture(Session::StartRegion, true);
}

void Kapture::TogglePause()
{
    if (m_session)
        m_session->togglePause();
}

void Kapture::Settings()
{
    openSettings();
}

void Kapture::Cancel()
{
    if (m_session)
        m_session->cancel();
}

void Kapture::TestSelect(int x, int y, int w, int h)
{
    if (m_session)
        m_session->testSelect(QRectF(x, y, w, h));
}

void Kapture::TestPick(int x, int y)
{
    if (m_session)
        m_session->testPick(QPointF(x, y));
}

// Sends a real (synthetic) mouse click through the overlay window, so it takes
// the same path through the QML items as a click with the mouse.
void Kapture::TestClick(int x, int y)
{
    for (auto it = m_overlays.cbegin(); it != m_overlays.cend(); ++it) {
        if (!it.key()->geometry().contains(x, y))
            continue;
        QQuickWindow *w = it.value();
        const QPointF local = QPointF(x, y) - it.key()->geometry().topLeft();
        const QPointF global(x, y);
        QMouseEvent press(QEvent::MouseButtonPress, local, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(w, &press);
        QMouseEvent release(QEvent::MouseButtonRelease, local, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(w, &release);
        return;
    }
}

void Kapture::TestInput(const QString &kind, int x, int y)
{
    if (!m_session)
        return;
    const QPointF p(x, y);
    if (kind == QLatin1String("press"))
        m_session->press(p, Qt::LeftButton, 0);
    else if (kind == QLatin1String("move"))
        m_session->move(p);
    else if (kind == QLatin1String("release"))
        m_session->release(p);
    else if (kind == QLatin1String("key"))
        m_session->key(x, y);
}

void Kapture::TestTool(const QString &tool)
{
    if (m_session)
        m_session->setTool(tool);
}

void Kapture::TestAction(const QString &action)
{
    if (m_session)
        QMetaObject::invokeMethod(m_session, action.toLatin1().constData());
}

void Kapture::TestSaveTo(const QString &path)
{
    m_testSaveTo = path;
}

void Kapture::Quit()
{
    QCoreApplication::quit();
}

void Kapture::capture(Session::Start start, bool record)
{
    if (m_session || m_capturing)
        return;
    m_capturing = true;
    QElapsedTimer timer;
    timer.start();
    m_grabber.grab(m_config->screenshotCursor(), [this, start, record, timer](const Grabber::Images &images) {
        m_capturing = false;
        qCInfo(lcKapture) << "screens captured after" << timer.elapsed() << "ms";
        if (images.isEmpty()) {
            notifyError(QStringLiteral("Could not capture the screen. KWin refused the screenshot; is Kapture's desktop file installed?"));
            return;
        }
        auto *session = new Session(this, images, this);
        m_session = session;
        connect(session, &Session::finished, this, &Kapture::endSession);
        session->begin(start, record);
        for (auto it = m_overlays.cbegin(); it != m_overlays.cend(); ++it)
            it.value()->start(session, images.value(it.key()), timer);
    });
}

void Kapture::endSession()
{
    for (Overlay *o : std::as_const(m_overlays))
        o->stop();
    if (m_session)
        m_session->deleteLater();
    m_session = nullptr;
}

// ---------------------------------------------------------------- output

void Kapture::copyImage(const QImage &image)
{
    // The PNG is only encoded when someone pastes (or Klipper asks).
    QGuiApplication::clipboard()->setImage(image);
}

void Kapture::saveImage(const QImage &image)
{
    const QString path = QStringLiteral("%1/%2.png").arg(m_config->screenshotDir(), m_config->newFileName());
    QThreadPool::globalInstance()->start([this, image, path]() {
        const bool ok = writeImage(image, path);
        QMetaObject::invokeMethod(this, [this, ok, path, image]() {
            if (ok)
                notifySaved(path, image);
            else
                notifyError(QStringLiteral("Could not save %1").arg(path));
        });
    });
}

void Kapture::saveImageAs(const QImage &image)
{
    auto *dlg = new QFileDialog(nullptr, QStringLiteral("Save Screenshot"),
                                QStringLiteral("%1/%2.png").arg(m_config->screenshotDir(), m_config->newFileName()));
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setAcceptMode(QFileDialog::AcceptSave);
    dlg->setNameFilters({QStringLiteral("PNG image (*.png)"), QStringLiteral("JPEG image (*.jpg *.jpeg)"),
                         QStringLiteral("WebP image (*.webp)")});
    dlg->setDefaultSuffix(QStringLiteral("png"));
    connect(dlg, &QFileDialog::fileSelected, this, [this, image](const QString &path) {
        QThreadPool::globalInstance()->start([this, image, path]() {
            const bool ok = writeImage(image, path);
            QMetaObject::invokeMethod(this, [this, ok, path, image]() {
                if (ok)
                    notifySaved(path, image);
                else
                    notifyError(QStringLiteral("Could not save %1").arg(path));
            });
        });
    });
    dlg->open();
}

void Kapture::saveRecording(const QString &tempFile, QObject *context, std::function<void()> done)
{
    const QString ext = QFileInfo(tempFile).suffix();
    if (!m_testSaveTo.isEmpty()) {
        const QString path = m_testSaveTo + QLatin1Char('.') + ext;
        m_testSaveTo.clear();
        QFile::remove(path);
        QFile::rename(tempFile, path) ? notifySaved(path, {}) : notifyError(QStringLiteral("Could not save %1").arg(path));
        QMetaObject::invokeMethod(context, [done = std::move(done)]() { done(); }, Qt::QueuedConnection);
        return;
    }
    auto *dlg = new QFileDialog(nullptr, QStringLiteral("Save Recording"),
                                QStringLiteral("%1/%2.%3").arg(m_config->recordingDir(), m_config->newFileName(true), ext));
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setAcceptMode(QFileDialog::AcceptSave);
    dlg->setNameFilters({QStringLiteral("%1 file (*.%2)").arg(ext.toUpper(), ext)});
    dlg->setDefaultSuffix(ext);

    auto handled = std::make_shared<bool>(false);
    connect(dlg, &QFileDialog::fileSelected, this, [this, tempFile, handled](const QString &path) {
        *handled = true;
        if (QFileInfo(path) == QFileInfo(tempFile))
            return;
        QFile::remove(path); // the dialog already asked before overwriting
        if (QFile::rename(tempFile, path)) {
            notifySaved(path, {});
            return;
        }
        // Another file system: copy in the background.
        QThreadPool::globalInstance()->start([this, tempFile, path]() {
            const bool ok = QFile::copy(tempFile, path);
            QFile::remove(tempFile);
            QMetaObject::invokeMethod(this, [this, ok, path]() {
                ok ? notifySaved(path, {}) : notifyError(QStringLiteral("Could not save %1").arg(path));
            });
        });
    });
    connect(dlg, &QDialog::finished, context, [tempFile, handled, done = std::move(done)]() {
        if (!*handled) {
            // Not saved: keep the last one around instead of losing it.
            const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
            QDir().mkpath(cache);
            const QString keep = QStringLiteral("%1/unsaved-recording.%2").arg(cache, QFileInfo(tempFile).suffix());
            QFile::remove(keep);
            if (!QFile::rename(tempFile, keep))
                QFile::remove(tempFile);
        }
        done();
    });
    dlg->open();
}

void Kapture::notifySaved(const QString &path, const QImage &thumbnail)
{
    auto *n = new KNotification(QStringLiteral("saved"));
    n->setTitle(thumbnail.isNull() ? QStringLiteral("Recording saved") : QStringLiteral("Screenshot saved"));
    n->setText(QFileInfo(path).fileName());
    n->setUrls({QUrl::fromLocalFile(path)});
    n->sendEvent();
}

void Kapture::notifyError(const QString &message)
{
    if (message.isEmpty())
        return;
    qWarning("kapture: %s", qPrintable(message));
    auto *n = new KNotification(QStringLiteral("error"));
    n->setTitle(QStringLiteral("Kapture"));
    n->setText(message);
    n->sendEvent();
}

QQuickWindow *Kapture::openSettings(int page)
{
    if (!m_settings) {
        QQmlComponent component(&m_engine, QStringLiteral("Kapture"), QStringLiteral("Settings"));
        QObject *obj = component.create();
        m_settings = qobject_cast<QQuickWindow *>(obj);
        if (!m_settings) {
            qWarning("kapture: cannot load Settings.qml: %s", qPrintable(component.errorString()));
            delete obj;
            return nullptr;
        }
    }
    // Current global shortcuts, read fresh: they may have changed in System Settings.
    QVariantList shortcuts;
    for (const char *id : {"region", "fullscreen", "activewindow", "windowundercursor", "record", "pause"}) {
        QAction *a = m_actions.value(QLatin1String(id));
        if (!a)
            continue;
        QStringList keys;
        for (const QKeySequence &k : KGlobalAccel::self()->shortcut(a))
            keys << k.toString(QKeySequence::NativeText);
        shortcuts << QVariantMap{{QStringLiteral("label"), a->text()}, {QStringLiteral("keys"), keys.join(QStringLiteral(", "))}};
    }
    m_settings->setProperty("shortcuts", shortcuts);
    m_settings->setProperty("micDevices", AudioDevices::inputs());
    if (page >= 0)
        m_settings->setProperty("page", page);
    if (qEnvironmentVariableIsSet("KAPTURE_SETTINGS_PAGE")) // for screenshots of each page
        m_settings->setProperty("page", qEnvironmentVariableIntValue("KAPTURE_SETTINGS_PAGE"));
    if (const QString shot = qEnvironmentVariable("KAPTURE_SETTINGS_SHOT"); !shot.isEmpty())
        QTimer::singleShot(1500, m_settings, [w = m_settings, shot]() { w->grabWindow().save(shot); });
    m_settings->show();
    m_settings->raise();
    m_settings->requestActivate();
    return m_settings;
}
