import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import Glint

// The controls next to the selection: the main bar, and while a drawing tool
// is active a separate box with its colour and thickness to its left. Session
// places the whole thing so it does not cover the selection if it can avoid it.
Item {
    id: bar

    property Session session
    readonly property bool frozen: session?.frozen ?? false
    readonly property bool recording: session?.mode === Session.Recording || session?.mode === Session.Paused
    readonly property bool busy: session?.mode === Session.Finishing
    readonly property color textColor: main.palette.windowText
    // The main bar, so the overlay can anchor the options popup to it.
    readonly property Item mainBox: main
    readonly property bool noAudio: config.format === "gif" || config.format === "webp"
    readonly property bool penOptions: frozen && (session?.tool.length ?? 0) > 0

    implicitWidth: row.implicitWidth
    implicitHeight: row.implicitHeight

    Row {
        id: row
        spacing: 14

        // Editing: tools, undo/redo and, while a tool is active, its colour
        // and thickness. Its own box, beside the main bar.
        Box {
            visible: bar.frozen
            anchors.verticalCenter: parent.verticalCenter
            contentItem: RowLayout {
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
                Separator { baseColor: bar.textColor }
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
                Separator { baseColor: bar.textColor; visible: bar.penOptions }
                RowLayout {
                    visible: bar.penOptions
                    spacing: 4
                Repeater {
                    model: ["#ff3b30", "#ff9500", "#ffcc00", "#34c759", "#0a84ff", "#af52de", "#ffffff", "#000000"]
                    delegate: Rectangle {
                        required property string modelData
                        Layout.leftMargin: 2
                        width: 20; height: 20; radius: 10
                        color: modelData
                        border.width: Qt.colorEqual(config.penColor, modelData) ? 3 : 1
                        border.color: Qt.colorEqual(config.penColor, modelData) ? main.palette.highlight : Qt.rgba(0.5, 0.5, 0.5, 0.8)
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: config.penColor = parent.modelData
                        }
                    }
                }
                Separator { baseColor: bar.textColor }
                Repeater {
                    model: [2, 4, 8]
                    delegate: Rectangle {
                        required property int modelData
                        width: 30; height: 30; radius: 4
                        color: config.penWidth === modelData ? main.palette.highlight : "transparent"
                        Rectangle {
                            anchors.centerIn: parent
                            width: parent.modelData + 3; height: width; radius: width / 2
                            color: config.penWidth === parent.modelData ? main.palette.highlightedText : bar.textColor
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: config.penWidth = parent.modelData
                        }
                    }
                }
                }
            }
        }

        Box {
            id: main
            anchors.verticalCenter: parent.verticalCenter

            contentItem: Item {
                implicitWidth: bar.frozen ? shotRow.implicitWidth : recRow.implicitWidth
                implicitHeight: bar.frozen ? shotRow.implicitHeight : recRow.implicitHeight

                // Screenshot actions.
                RowLayout {
                    id: shotRow
                    visible: bar.frozen
                    spacing: 0

                    ToolButton {
                        icon.name: "configure"; tip: "Options"
                        checkable: true; checked: bar.session?.optionsOpen ?? false
                        onClicked: bar.session.optionsOpen = !bar.session.optionsOpen
                    }
                    ToolButton {
                        icon.name: "media-record"; tip: "Record this area"; keys: "Ctrl+R"
                        onClicked: bar.session.record()
                    }
                    Separator { baseColor: bar.textColor }
                    ToolButton {
                        icon.name: "document-save-as"; tip: "Save…"; keys: "Ctrl+S"
                        onClicked: bar.session.saveAs()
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
                    id: recRow
                    visible: !bar.frozen
                    spacing: 0

                    ToolButton {
                        icon.name: bar.recording ? "media-playback-stop" : "media-record"
                        tip: bar.recording ? "Stop and save" : "Start recording"
                        keys: bar.session?.shortcutText("record") ?? ""
                        enabled: !bar.busy
                        onClicked: bar.session.toggleRecording()
                    }
                    ToolButton {
                        icon.name: bar.session?.mode === Session.Paused ? "media-playback-start" : "media-playback-pause"
                        tip: bar.session?.mode === Session.Paused ? "Resume" : "Pause"
                        keys: bar.session?.shortcutText("pause") ?? ""
                        enabled: bar.recording
                        onClicked: bar.session.togglePause()
                    }
                    QQC2.Label {
                        id: timeLabel
                        // Fixed width, so the bar does not jitter while counting.
                        Layout.preferredWidth: Math.max(implicitWidth, timeMetrics.width)
                        Layout.leftMargin: 6
                        horizontalAlignment: Text.AlignHCenter
                        text: bar.busy ? "Saving…" : (bar.session?.elapsed ?? "")
                        font.features: { "tnum": 1 }
                        color: bar.session?.mode === Session.Recording ? "#da4453" : bar.textColor
                        TextMetrics { id: timeMetrics; text: "00:00"; font: timeLabel.font }
                    }
                    Separator { baseColor: bar.textColor }
                    // Clear on/off switches for the audio sources.
                    AudioToggle {
                        Layout.leftMargin: 4
                        label: "Sound"
                        on: config.systemAudio && !bar.noAudio
                        iconOn: "audio-speakers-symbolic"
                        tip: bar.noAudio ? "GIF and WebP have no sound"
                            : config.systemAudio ? "Recording system sound — click to turn off" : "Not recording system sound — click to turn on"
                        enabled: !bar.recording && !bar.busy && !bar.noAudio
                        onClicked: config.systemAudio = !config.systemAudio
                    }
                    AudioToggle {
                        Layout.leftMargin: 4
                        Layout.rightMargin: 4
                        label: "Mic"
                        on: config.microphone && !bar.noAudio
                        iconOn: "audio-input-microphone"
                        tip: bar.noAudio ? "GIF and WebP have no sound"
                            : config.microphone ? "Recording microphone — click to turn off" : "Not recording microphone — click to turn on"
                        enabled: !bar.recording && !bar.busy && !bar.noAudio
                        onClicked: config.microphone = !config.microphone
                    }
                    ToolButton {
                        icon.name: "configure"
                        tip: "Format, frame rate, cursor (" + config.format.toUpperCase() + ", " + config.fps + " fps)"
                        checkable: true; checked: bar.session?.optionsOpen ?? false
                        onClicked: bar.session.optionsOpen = !bar.session.optionsOpen
                    }
                    Separator { baseColor: bar.textColor }
                    ToolButton {
                        icon.name: "dialog-close"
                        tip: bar.recording ? "Stop, save and close" : "Close"
                        onClicked: bar.session.cancel()
                    }
                }
            }
        }
    }
}
