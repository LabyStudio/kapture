#include "kapture.h"

#include <KLocalizedString>

#include <QApplication>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QQuickStyle>
#include <QTimer>

// `kapture` with no arguments captures a region (that is what the launcher does).
// The first instance stays resident; later ones forward their request to it
// over D-Bus and exit right away.
int main(int argc, char **argv)
{
    QApplication::setApplicationName(QStringLiteral("kapture"));
    QApplication::setApplicationDisplayName(QStringLiteral("Kapture"));
    QApplication::setApplicationVersion(QStringLiteral(KAPTURE_VERSION));
    QApplication::setDesktopFileName(QStringLiteral("de.labystudio.kapture"));
    QApplication app(argc, argv);
    // Before any QML engine or translated string: i18n() and the QML side
    // look up translations in this domain.
    KLocalizedString::setApplicationDomain("kapture");
    // Breeze for the QML controls, like every KDE app. Without this Kapture
    // falls back to Qt's plain style whenever the session does not export
    // QT_QUICK_CONTROLS_STYLE (e.g. when started by systemd or autostart).
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
        QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
    QApplication::setQuitOnLastWindowClosed(false);

    QCommandLineParser parser;
    parser.setApplicationDescription(i18n("Screenshots and screen recordings for KDE Plasma"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QList<std::pair<QString, QString>> modes{
        {QStringLiteral("region"), i18n("Select a region or window (default)")},
        {QStringLiteral("fullscreen"), i18n("Select the screen under the cursor")},
        {QStringLiteral("active-window"), i18n("Select the active window")},
        {QStringLiteral("window-under-cursor"), i18n("Select the window under the cursor")},
        {QStringLiteral("record"), i18n("Start or stop a recording")},
        {QStringLiteral("settings"), i18n("Open the settings")},
        {QStringLiteral("daemon"), i18n("Only start in the background")},
        {QStringLiteral("quit"), i18n("Stop the running instance")},
    };
    for (const auto &[name, help] : modes)
        parser.addOption(QCommandLineOption(name, help));
    parser.process(app);

    QString method = QStringLiteral("Region");
    if (parser.isSet(QStringLiteral("fullscreen")))
        method = QStringLiteral("FullScreen");
    else if (parser.isSet(QStringLiteral("active-window")))
        method = QStringLiteral("ActiveWindow");
    else if (parser.isSet(QStringLiteral("window-under-cursor")))
        method = QStringLiteral("WindowUnderCursor");
    else if (parser.isSet(QStringLiteral("record")))
        method = QStringLiteral("ToggleRecording");
    else if (parser.isSet(QStringLiteral("settings")))
        method = QStringLiteral("Settings");
    else if (parser.isSet(QStringLiteral("quit")))
        method = QStringLiteral("Quit");
    else if (parser.isSet(QStringLiteral("daemon")))
        method.clear();

    auto bus = QDBusConnection::sessionBus();
    const QString service = QStringLiteral("de.labystudio.kapture");
    if (!bus.registerService(service)) {
        if (!method.isEmpty()) {
            bus.call(QDBusMessage::createMethodCall(service, QStringLiteral("/"), service, method), QDBus::Block, 2000);
        }
        return 0;
    }
    if (method == QLatin1String("Quit"))
        return 0;

    Kapture kapture;
    bus.registerObject(QStringLiteral("/"), &kapture, QDBusConnection::ExportScriptableSlots);
    if (!method.isEmpty())
        QTimer::singleShot(0, &kapture, [&kapture, method]() { QMetaObject::invokeMethod(&kapture, method.toLatin1().constData()); });
    return app.exec();
}
