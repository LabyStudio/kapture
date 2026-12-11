import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import Glint

// The action bar next to the selection. Two faces: screenshot (frozen) and
// recording (live desktop). Extra rows (tool options, settings) grow it, and
// Session re-places it so it never covers the selection if it can avoid it.
QQC2.Control {
    id: bar

    property Session session
    readonly property bool frozen: session?.frozen ?? false
    readonly property bool recording: session !== null && (session.mode === Session.Recording || session.mode === Session.Paused)
    readonly property bool busy: session !== null && session.mode === Session.Finishing
    property bool showOptions: false

    padding: 4
    hoverEnabled: true

    background: Rectangle {
        color: bar.palette.window
        border.color: Qt.rgba(bar.palette.windowText.r, bar.palette.windowText.g, bar.palette.windowText.b, 0.2)
        radius: 6
    }

    contentItem: ColumnLayout {
        spacing: 2

        // Pen options: colour and thickness.
        RowLayout {
            visible: bar.frozen && bar.session?.tool.length > 0
            spacing: 4
            Repeater {
                model: ["#ff3b30", "#ff9500", "#ffcc00", "#34c759", "#0a84ff", "#af52de", "#ffffff", "#000000"]
                delegate: Rectangle {
                    required property string modelData
                    width: 20; height: 20; radius: 10
                    color: modelData
                    border.width: Qt.colorEqual(config.penColor, modelData) ? 3 : 1
                    border.color: Qt.colorEqual(config.penColor, modelData) ? bar.palette.highlight : Qt.rgba(0.5, 0.5, 0.5, 0.8)
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: config.penColor = parent.modelData
                    }
                }
            }
            Separator {}
            Repeater {
                model: [2, 4, 8]
                delegate: Rectangle {
                    required property int modelData
                    width: 24; height: 24; radius: 4
                    color: config.penWidth === modelData ? bar.palette.highlight : "transparent"
                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.modelData + 3; height: width; radius: width / 2
                        color: config.penWidth === parent.modelData ? bar.palette.highlightedText : bar.palette.windowText
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: config.penWidth = parent.modelData
                    }
                }
            }
        }

        // Options (the ⚙ button).
        GridLayout {
            visible: bar.showOptions
            columns: 2
            columnSpacing: 8
            rowSpacing: 0
            Layout.margins: 4

            QQC2.CheckBox {
                Layout.columnSpan: 2
                text: bar.frozen ? "Include mouse cursor (next capture)" : "Include mouse cursor"
                focusPolicy: Qt.NoFocus
                enabled: !bar.recording
                checked: bar.frozen ? config.screenshotCursor : config.recordCursor
                onToggled: bar.frozen ? (config.screenshotCursor = checked) : (config.recordCursor = checked)
            }
            QQC2.CheckBox {
                Layout.columnSpan: 2
                visible: bar.frozen
                text: "Also copy when saving"
                focusPolicy: Qt.NoFocus
                checked: config.copyOnSave
                onToggled: config.copyOnSave = checked
            }
            QQC2.Label {
                visible: !bar.frozen
                text: "Format"
            }
            // Button rows instead of combo boxes: while recording only the bar
            // itself takes input, so a drop-down list could not be clicked.
            Row {
                visible: !bar.frozen
                Repeater {
                    model: [["MP4", "mp4"], ["WebM", "webm"], ["GIF", "gif"], ["WebP", "webp"]]
                    delegate: QQC2.Button {
                        required property var modelData
                        text: modelData[0]
                        flat: true
                        checkable: true
                        focusPolicy: Qt.NoFocus
                        enabled: !bar.recording && !bar.busy
                        checked: config.format === modelData[1]
                        onClicked: config.format = modelData[1]
                    }
                }
            }
            QQC2.Label {
                visible: !bar.frozen
                text: "Frame rate"
            }
            Row {
                visible: !bar.frozen
                Repeater {
                    model: [24, 30, 60, 120]
                    delegate: QQC2.Button {
                        required property int modelData
                        text: modelData
                        flat: true
                        checkable: true
                        focusPolicy: Qt.NoFocus
                        enabled: !bar.recording && !bar.busy
                        checked: config.fps === modelData
                        onClicked: config.fps = modelData
                    }
                }
            }
            QQC2.Button {
                Layout.columnSpan: 2
                text: "Settings…"
                icon.name: "configure"
                focusPolicy: Qt.NoFocus
                flat: true
                onClicked: bar.session.openSettings()
            }
        }

        // Screenshot actions.
        RowLayout {
            visible: bar.frozen
            spacing: 0

            ToolButton {
                icon.name: "draw-freehand"; tip: "Pen"; keys: "P"
                checkable: true; checked: bar.session?.tool === "pen"
                onClicked: bar.session.tool = "pen"
            }
            ToolButton {
                icon.name: "draw-arrow"; tip: "Arrow"; keys: "A"
                checkable: true; checked: bar.session?.tool === "arrow"
                onClicked: bar.session.tool = "arrow"
            }
            ToolButton {
                icon.name: "draw-rectangle"; tip: "Rectangle"; keys: "R"
                checkable: true; checked: bar.session?.tool === "rect"
                onClicked: bar.session.tool = "rect"
            }
            ToolButton {
                icon.name: "draw-text"; tip: "Text"; keys: "T"
                checkable: true; checked: bar.session?.tool === "text"
                onClicked: bar.session.tool = "text"
            }
            ToolButton {
                icon.name: "blurfx"; tip: "Pixelate (hide private details)"; keys: "X"
                checkable: true; checked: bar.session?.tool === "pixelate"
                onClicked: bar.session.tool = "pixelate"
            }
            ToolButton {
                icon.name: "edit-undo"; tip: "Undo"; keys: "Ctrl+Z"
                enabled: bar.session?.canUndo ?? false
                onClicked: bar.session.undo()
            }
            ToolButton {
                icon.name: "edit-redo"; tip: "Redo"; keys: "Ctrl+Shift+Z"
                enabled: bar.session?.canRedo ?? false
                onClicked: bar.session.redo()
            }
            Separator {}
            ToolButton {
                icon.name: "configure"; tip: "Options"
                checkable: true; checked: bar.showOptions
                onClicked: bar.showOptions = !bar.showOptions
            }
            ToolButton {
                icon.name: "media-record"; tip: "Record this area"; keys: "Ctrl+R"
                onClicked: { bar.showOptions = false; bar.session.record(); }
            }
            Separator {}
            ToolButton {
                icon.name: "document-save-as"; tip: "Save as…"; keys: "Ctrl+Shift+S"
                onClicked: bar.session.saveAs()
            }
            ToolButton {
                icon.name: "document-save"; tip: "Save to " + config.screenshotDir; keys: "Ctrl+S"
                onClicked: bar.session.save()
            }
            ToolButton {
                icon.name: "edit-copy"; tip: "Copy and close"; keys: "Enter, Esc"
                onClicked: bar.session.copy()
            }
            ToolButton {
                icon.name: "dialog-close"; tip: "Close without copying"; keys: "Ctrl+Q"
                onClicked: bar.session.cancel()
            }
        }

        // Recording controls.
        RowLayout {
            visible: !bar.frozen
            spacing: 0

            ToolButton {
                icon.name: bar.recording ? "media-playback-stop" : "media-record"
                icon.color: bar.recording ? "transparent" : "#da4453"
                tip: bar.recording ? "Stop and save" : "Start recording"
                keys: bar.session ? bar.session.shortcutText("record") : ""
                enabled: !bar.busy
                onClicked: { bar.showOptions = false; bar.session.toggleRecording(); }
            }
            ToolButton {
                icon.name: bar.session && bar.session?.mode === Session.Paused ? "media-playback-start" : "media-playback-pause"
                tip: bar.session && bar.session?.mode === Session.Paused ? "Resume" : "Pause"
                keys: bar.session ? bar.session.shortcutText("pause") : ""
                enabled: bar.recording
                onClicked: bar.session.togglePause()
            }
            QQC2.Label {
                Layout.leftMargin: 4
                Layout.rightMargin: 6
                Layout.minimumWidth: implicitWidth
                text: bar.busy ? "Saving…" : bar.session ? bar.session.elapsed : ""
                font.features: { "tnum": 1 }
                color: bar.session && bar.session?.mode === Session.Recording ? "#da4453" : bar.palette.windowText
            }
            Separator {}
            ToolButton {
                icon.name: config.systemAudio ? "audio-volume-high" : "audio-volume-muted"
                tip: config.systemAudio ? "System sound: on" : "System sound: off"
                checkable: true; checked: config.systemAudio
                enabled: !bar.recording && !bar.busy && config.format !== "gif" && config.format !== "webp"
                onClicked: config.systemAudio = !config.systemAudio
            }
            ToolButton {
                icon.name: config.microphone ? "audio-input-microphone" : "microphone-sensitivity-muted"
                tip: config.microphone ? "Microphone: on" : "Microphone: off"
                checkable: true; checked: config.microphone
                enabled: !bar.recording && !bar.busy && config.format !== "gif" && config.format !== "webp"
                onClicked: config.microphone = !config.microphone
            }
            ToolButton {
                icon.name: "configure"
                tip: "Format, frame rate, cursor (" + config.format.toUpperCase() + ", " + config.fps + " fps)"
                checkable: true; checked: bar.showOptions
                onClicked: bar.showOptions = !bar.showOptions
            }
            Separator {}
            ToolButton {
                icon.name: "dialog-close"
                tip: bar.recording ? "Stop, save and close" : "Close"
                onClicked: bar.session.cancel()
            }
        }
    }
}
