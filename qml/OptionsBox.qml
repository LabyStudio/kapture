import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import Glint

// Popup with the capture options, opened by the ⚙ button.
Box {
    id: box
    property Session session
    readonly property bool frozen: session?.frozen ?? false
    readonly property bool recording: session?.mode === Session.Recording || session?.mode === Session.Paused
    readonly property bool locked: recording || session?.mode === Session.Finishing

    padding: 8

    contentItem: GridLayout {
        columns: 2
        columnSpacing: 10
        rowSpacing: 2

        QQC2.CheckBox {
            Layout.columnSpan: 2
            text: box.frozen ? "Include mouse cursor (next capture)" : "Include mouse cursor"
            focusPolicy: Qt.NoFocus
            enabled: !box.locked
            checked: box.frozen ? config.screenshotCursor : config.recordCursor
            onToggled: box.frozen ? (config.screenshotCursor = checked) : (config.recordCursor = checked)
        }
        QQC2.CheckBox {
            Layout.columnSpan: 2
            visible: box.frozen
            text: "Also copy when saving"
            focusPolicy: Qt.NoFocus
            checked: config.copyOnSave
            onToggled: config.copyOnSave = checked
        }

        // Button rows instead of drop-down lists: while recording only the
        // controls take input, so a list opening elsewhere could not be clicked.
        QQC2.Label {
            visible: !box.frozen
            text: "Format"
        }
        Row {
            visible: !box.frozen
            Repeater {
                model: [["MP4", "mp4"], ["WebM", "webm"], ["GIF", "gif"], ["WebP", "webp"]]
                delegate: QQC2.Button {
                    required property var modelData
                    text: modelData[0]
                    flat: true
                    checkable: true
                    focusPolicy: Qt.NoFocus
                    enabled: !box.locked
                    checked: config.format === modelData[1]
                    onClicked: config.format = modelData[1]
                }
            }
        }
        QQC2.Label {
            visible: !box.frozen
            text: "Frame rate"
        }
        Row {
            visible: !box.frozen
            Repeater {
                model: [24, 30, 60, 120]
                delegate: QQC2.Button {
                    required property int modelData
                    text: modelData
                    flat: true
                    checkable: true
                    focusPolicy: Qt.NoFocus
                    enabled: !box.locked
                    checked: config.fps === modelData
                    onClicked: config.fps = modelData
                }
            }
        }

        QQC2.Button {
            Layout.columnSpan: 2
            Layout.topMargin: 4
            text: box.frozen ? "Settings… (closes the screenshot)" : "Settings…"
            icon.name: "configure"
            focusPolicy: Qt.NoFocus
            flat: true
            onClicked: box.session.openSettings()
        }
    }
}
