import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.ApplicationWindow {
    id: window
    title: "Glint Settings"
    width: 560
    height: 640
    minimumWidth: 480
    minimumHeight: 480

    FolderDialog {
        id: folderDialog
        property string target
        onAccepted: config[target] = config.urlToPath(selectedFolder)
    }

    QQC2.ScrollView {
        anchors.fill: parent

        Kirigami.FormLayout {
            width: window.width - 40
            x: 20

            Kirigami.Separator {
                Kirigami.FormData.isSection: true
                Kirigami.FormData.label: "Saving"
            }
            RowLayout {
                Kirigami.FormData.label: "Screenshots:"
                QQC2.TextField {
                    Layout.fillWidth: true
                    text: config.screenshotDir
                    onEditingFinished: config.screenshotDir = text
                }
                QQC2.Button {
                    icon.name: "document-open-folder"
                    onClicked: { folderDialog.target = "screenshotDir"; folderDialog.currentFolder = "file://" + config.screenshotDir; folderDialog.open(); }
                }
            }
            RowLayout {
                Kirigami.FormData.label: "Recordings:"
                QQC2.TextField {
                    Layout.fillWidth: true
                    text: config.recordingDir
                    onEditingFinished: config.recordingDir = text
                }
                QQC2.Button {
                    icon.name: "document-open-folder"
                    onClicked: { folderDialog.target = "recordingDir"; folderDialog.currentFolder = "file://" + config.recordingDir; folderDialog.open(); }
                }
            }
            QQC2.TextField {
                Kirigami.FormData.label: "File name:"
                Layout.fillWidth: true
                text: config.fileNamePattern
                onEditingFinished: config.fileNamePattern = text
            }
            QQC2.Label {
                text: "e.g. " + (config.fileNamePattern, config.newFileName()) + "  ·  date format, 'quoted' text stays as is"
                opacity: 0.7
                font: Kirigami.Theme.smallFont
            }
            QQC2.CheckBox {
                Kirigami.FormData.label: "Screenshots:"
                text: "Also copy to the clipboard when saving"
                checked: config.copyOnSave
                onToggled: config.copyOnSave = checked
            }
            QQC2.CheckBox {
                text: "Include the mouse cursor"
                checked: config.screenshotCursor
                onToggled: config.screenshotCursor = checked
            }

            Kirigami.Separator {
                Kirigami.FormData.isSection: true
                Kirigami.FormData.label: "Recording"
            }
            QQC2.ComboBox {
                Kirigami.FormData.label: "Format:"
                textRole: "text"
                valueRole: "value"
                model: [
                    { text: "MP4 (H.264, hardware encoded)", value: "mp4" },
                    { text: "WebM (VP9)", value: "webm" },
                    { text: "GIF", value: "gif" },
                    { text: "WebP (animated)", value: "webp" }
                ]
                currentIndex: Math.max(0, indexOfValue(config.format))
                onActivated: config.format = currentValue
            }
            QQC2.ComboBox {
                Kirigami.FormData.label: "Frame rate:"
                model: [24, 30, 60, 120]
                displayText: currentValue + " fps"
                currentIndex: Math.max(0, indexOfValue(config.fps))
                onActivated: config.fps = currentValue
            }
            RowLayout {
                Kirigami.FormData.label: "Quality:"
                QQC2.Slider {
                    Layout.fillWidth: true
                    from: 0; to: 100; stepSize: 5
                    value: config.quality
                    onMoved: config.quality = value
                }
                QQC2.Label { text: config.quality + "%" }
            }
            QQC2.CheckBox {
                Kirigami.FormData.label: "Audio:"
                text: "Record system sound"
                checked: config.systemAudio
                onToggled: config.systemAudio = checked
            }
            QQC2.CheckBox {
                text: "Record the microphone"
                checked: config.microphone
                onToggled: config.microphone = checked
            }
            QQC2.CheckBox {
                Kirigami.FormData.label: "Cursor:"
                text: "Include the mouse cursor"
                checked: config.recordCursor
                onToggled: config.recordCursor = checked
            }

            Kirigami.Separator {
                Kirigami.FormData.isSection: true
                Kirigami.FormData.label: "Shortcuts"
            }
            QQC2.Button {
                Kirigami.FormData.label: "Global shortcuts:"
                text: "Change in System Settings…"
                icon.name: "preferences-desktop-keyboard-shortcut"
                onClicked: config.openShortcutSettings()
            }
            QQC2.Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                opacity: 0.7
                text: "In the overlay: Enter or Esc copy and close, Ctrl+S saves, Ctrl+Shift+S saves as, Ctrl+R records, "
                    + "Ctrl+Q closes, P/A/R/T/X pick a tool, Ctrl+Z / Ctrl+Shift+Z undo and redo, arrow keys move the "
                    + "selection (Shift: resize), right click starts over."
            }
        }
    }
}
