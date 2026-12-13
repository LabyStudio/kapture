#pragma once

#include <QColor>
#include <QObject>
#include <QSettings>

// All user settings, stored in ~/.config/kapture/kapture.conf. One instance, shared
// by the C++ side and QML (as the "config" context property).
class Config : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString screenshotDir READ screenshotDir WRITE setScreenshotDir NOTIFY changed)
    Q_PROPERTY(QString recordingDir READ recordingDir WRITE setRecordingDir NOTIFY changed)
    // QDateTime formats for new file names; text in 'single quotes' stays as is.
    Q_PROPERTY(QString screenshotPattern READ screenshotPattern WRITE setScreenshotPattern NOTIFY changed)
    Q_PROPERTY(QString recordingPattern READ recordingPattern WRITE setRecordingPattern NOTIFY changed)
    Q_PROPERTY(bool screenshotCursor READ screenshotCursor WRITE setScreenshotCursor NOTIFY changed)
    Q_PROPERTY(bool recordCursor READ recordCursor WRITE setRecordCursor NOTIFY changed)
    Q_PROPERTY(bool copyOnSave READ copyOnSave WRITE setCopyOnSave NOTIFY changed)
    Q_PROPERTY(QString format READ format WRITE setFormat NOTIFY changed)
    Q_PROPERTY(int fps READ fps WRITE setFps NOTIFY changed)
    Q_PROPERTY(int quality READ quality WRITE setQuality NOTIFY changed)
    Q_PROPERTY(bool systemAudio READ systemAudio WRITE setSystemAudio NOTIFY changed)
    Q_PROPERTY(bool microphone READ microphone WRITE setMicrophone NOTIFY changed)
    Q_PROPERTY(QColor penColor READ penColor WRITE setPenColor NOTIFY changed)
    // Microphone to record (PipeWire node.name); empty = the default input.
    Q_PROPERTY(QString micDevice READ micDevice WRITE setMicDevice NOTIFY changed)
    // Window selections include the title bar and borders.
    Q_PROPERTY(bool windowFrame READ windowFrame WRITE setWindowFrame NOTIFY changed)
    // Colour of the selection outline and handles; empty = the system accent colour.
    Q_PROPERTY(QString outlineColor READ outlineColor WRITE setOutlineColor NOTIFY changed)
    Q_PROPERTY(int penWidth READ penWidth WRITE setPenWidth NOTIFY changed)

public:
    explicit Config(QObject *parent = nullptr);

    QString screenshotDir() const { return str("screenshotDir", defaultDir("Pictures", "Screenshots")); }
    QString recordingDir() const { return str("recordingDir", defaultDir("Videos", "Kapture")); }
    QString screenshotPattern() const { return str("screenshotPattern", QStringLiteral("'Screenshot'_yyyy-MM-dd_HH-mm-ss")); }
    QString recordingPattern() const { return str("recordingPattern", QStringLiteral("'Recording'_yyyy-MM-dd_HH-mm-ss")); }
    bool screenshotCursor() const { return flag("screenshotCursor", false); }
    bool recordCursor() const { return flag("recordCursor", true); }
    bool copyOnSave() const { return flag("copyOnSave", true); }
    QString format() const { return str("format", QStringLiteral("mp4")); }
    int fps() const { return m_settings.value("fps", 60).toInt(); }
    int quality() const { return m_settings.value("quality", 80).toInt(); }
    bool systemAudio() const { return flag("systemAudio", true); }
    bool microphone() const { return flag("microphone", false); }
    QColor penColor() const { return QColor(str("penColor", QStringLiteral("#ff3b30"))); }
    QString micDevice() const { return str("micDevice", QString()); }
    bool windowFrame() const { return flag("windowFrame", false); }
    QString outlineColor() const { return str("outlineColor", QString()); }
    int penWidth() const { return m_settings.value("penWidth", 4).toInt(); }

    void setScreenshotDir(const QString &v) { set("screenshotDir", v); }
    void setRecordingDir(const QString &v) { set("recordingDir", v); }
    void setScreenshotPattern(const QString &v) { set("screenshotPattern", v); }
    void setRecordingPattern(const QString &v) { set("recordingPattern", v); }
    void setScreenshotCursor(bool v) { set("screenshotCursor", v); }
    void setRecordCursor(bool v) { set("recordCursor", v); }
    void setCopyOnSave(bool v) { set("copyOnSave", v); }
    void setFormat(const QString &v) { set("format", v); }
    void setFps(int v) { set("fps", v); }
    void setQuality(int v) { set("quality", v); }
    void setSystemAudio(bool v) { set("systemAudio", v); }
    void setMicrophone(bool v) { set("microphone", v); }
    void setPenColor(const QColor &v) { set("penColor", v.name()); }
    void setMicDevice(const QString &v) { set("micDevice", v); }
    void setWindowFrame(bool v) { set("windowFrame", v); }
    void setOutlineColor(const QString &v) { set("outlineColor", v); }
    void setPenWidth(int v) { set("penWidth", v); }

    // A new file name (without folder) from the screenshot or recording
    // pattern, e.g. "Screenshot_2026-12-11_14-03-22".
    Q_INVOKABLE QString newFileName(bool recording = false) const;
    // The same for a given pattern, for the live preview in Settings: the
    // pattern is an argument, so a QML binding re-evaluates when it changes.
    Q_INVOKABLE QString previewFileName(const QString &pattern, bool recording) const;
    // Turns a file:// URL from a QML folder dialog into a path.
    Q_INVOKABLE QString urlToPath(const QUrl &url) const;
    Q_INVOKABLE void openShortcutSettings() const;

Q_SIGNALS:
    void changed();

private:
    QString str(const char *key, const QString &def) const { return m_settings.value(key, def).toString(); }
    bool flag(const char *key, bool def) const { return m_settings.value(key, def).toBool(); }
    void set(const char *key, const QVariant &v);
    static QString defaultDir(const char *base, const char *sub);

    mutable QSettings m_settings;
};
