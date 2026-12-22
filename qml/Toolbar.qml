pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.ki18n
import Kapture

// The controls next to the selection, as a row of boxes: the editing box
// (drawing tools, undo/redo, and the active tool's colours and widths) while
// frozen; format/frame rate/sound and the record controls while recording;
// and the main box. Session places the row so it does not cover the
// selection if it can avoid it.
Item {
    id: bar

    property Session session
    readonly property bool frozen: session?.frozen ?? false
    readonly property bool recording: session?.mode === Session.Recording || session?.mode === Session.Paused
    readonly property bool busy: session?.mode === Session.Finishing
    // Making the GIF or WebP from the finished recording.
    readonly property bool converting: (session?.convertProgress ?? -1) >= 0
    readonly property color textColor: main.palette.windowText
    // All boxes as tall as the tallest visible one, so they line up.
    readonly property real boxHeight: Math.max(editBox.visible ? editBox.implicitHeight : 0,
                                               optBox.visible ? optBox.implicitHeight : 0,
                                               recBox.visible ? recBox.implicitHeight : 0,
                                               main.implicitHeight)
    // Global position of this screen, to report open drop-down lists.
    property point origin

    // A compact drop-down for the recording bar. Its open list is reported
    // to the session, so it takes clicks while everything else clicks through.
    component BarCombo: QQC2.ComboBox {
        id: combo
        // Just wide enough for the longest choice plus the arrow.
        Layout.preferredWidth: widest.advanceWidth + leftPadding + rightPadding + 36
        TextMetrics {
            id: widest
            font: combo.font
            text: combo.model.reduce((a, m) => m.text.length > a.length ? m.text : a, "")
        }
        property string tip
        property var current
        signal picked(var value)
        focusPolicy: Qt.NoFocus
        enabled: !bar.recording && !bar.busy
        textRole: "text"
        valueRole: "value"
        currentIndex: Math.max(0, model.findIndex(m => m.value === current))
        onActivated: picked(currentValue)
        hoverEnabled: true
        QQC2.ToolTip.visible: hovered && !popup.visible
        QQC2.ToolTip.delay: 350
        QQC2.ToolTip.text: tip
        function report() {
            if (!bar.session)
                return;
            if (!popup.visible) {
                bar.session.menuRect = Qt.rect(0, 0, 0, 0);
                return;
            }
            const p = combo.mapToItem(null, popup.x, popup.y);
            bar.session.menuRect = Qt.rect(p.x + bar.origin.x, p.y + bar.origin.y, popup.width, popup.height);
        }
        Connections {
            target: combo.popup
            function onOpened() { Qt.callLater(combo.report) }
            function onClosed() { combo.report() }
            function onHeightChanged() { combo.report() }
        }
    }
    readonly property bool noAudio: config.format === "gif" || config.format === "webp"
    readonly property bool penOptions: frozen && (session?.tool.length ?? 0) > 0

    implicitWidth: row.implicitWidth
    implicitHeight: row.implicitHeight

    // The gap between the boxes belongs to the toolbar too: a click there
    // must not reach the screen below.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
    }

    Row {
        id: row
        spacing: 6

        // Editing: tools, undo/redo and, while a tool is active, its colour
        // and thickness. Its own box, beside the main bar.
        Box {
            id: editBox
            height: bar.boxHeight
            visible: bar.frozen
            anchors.verticalCenter: parent.verticalCenter
            contentItem: RowLayout {
                spacing: 0
                ToolButton {
                    icon.name: "draw-freehand"; tip: KI18n.i18nc("@info:tooltip", "Pen"); keys: "P"
                    checkable: true; checked: bar.session?.tool === "pen"
                    onClicked: bar.session.tool = "pen"
                }
                ToolButton {
                    icon.name: "draw-arrow"; tip: KI18n.i18nc("@info:tooltip", "Arrow"); keys: "A"
                    checkable: true; checked: bar.session?.tool === "arrow"
                    onClicked: bar.session.tool = "arrow"
                }
                ToolButton {
                    icon.name: "draw-rectangle"; tip: KI18n.i18nc("@info:tooltip", "Rectangle"); keys: "R"
                    checkable: true; checked: bar.session?.tool === "rect"
                    onClicked: bar.session.tool = "rect"
                }
                ToolButton {
                    icon.name: "draw-text"; tip: KI18n.i18nc("@info:tooltip", "Text"); keys: "T"
                    checkable: true; checked: bar.session?.tool === "text"
                    onClicked: bar.session.tool = "text"
                }
                ToolButton {
                    icon.name: "blurfx"; tip: KI18n.i18nc("@info:tooltip", "Pixelate (hide private details)"); keys: "X"
                    checkable: true; checked: bar.session?.tool === "pixelate"
                    onClicked: bar.session.tool = "pixelate"
                }
                Separator { baseColor: bar.textColor }
                ToolButton {
                    icon.name: "edit-undo"; tip: KI18n.i18nc("@info:tooltip", "Undo"); keys: KI18n.i18nc("@info:tooltip keyboard shortcut", "Ctrl+Z")
                    enabled: bar.session?.canUndo ?? false
                    onClicked: bar.session.undo()
                }
                ToolButton {
                    icon.name: "edit-redo"; tip: KI18n.i18nc("@info:tooltip", "Redo"); keys: KI18n.i18nc("@info:tooltip keyboard shortcut", "Ctrl+Shift+Z")
                    enabled: bar.session?.canRedo ?? false
                    onClicked: bar.session.redo()
                }
                Separator { baseColor: bar.textColor; visible: bar.penOptions }
                RowLayout {
                    visible: bar.penOptions
                    spacing: 2
                Repeater {
                    model: ["#ff3b30", "#ff9500", "#ffcc00", "#34c759", "#0a84ff", "#af52de", "#ffffff", "#000000"]
                    delegate: Item {
                        id: swatch
                        required property string modelData
                        readonly property bool current: Qt.colorEqual(config.penColor, modelData)
                        Layout.preferredWidth: 26; Layout.preferredHeight: 26
                        Layout.alignment: Qt.AlignVCenter
                        // Selection: an accent ring with a gap around the dot.
                        Rectangle {
                            anchors.fill: parent
                            radius: width / 2
                            color: "transparent"
                            border.width: 2
                            border.color: swatch.current ? (systemAccent ?? main.palette.highlight)
                                : swatchArea.containsMouse ? Qt.rgba(bar.textColor.r, bar.textColor.g, bar.textColor.b, 0.4)
                                : "transparent"
                        }
                        Rectangle {
                            anchors.centerIn: parent
                            width: 18; height: 18; radius: 9
                            color: swatch.modelData
                            border.width: 1
                            border.color: Qt.rgba(0.5, 0.5, 0.5, 0.8)
                        }
                        MouseArea {
                            id: swatchArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: config.penColor = swatch.modelData
                        }
                    }
                }
                Separator { baseColor: bar.textColor }
                Repeater {
                    model: [2, 4, 8]
                    delegate: Rectangle {
                        id: widthItem
                        required property int modelData
                        width: 30; height: 30; radius: 4
                        color: config.penWidth === modelData ? main.palette.highlight : "transparent"
                        Rectangle {
                            anchors.centerIn: parent
                            width: widthItem.modelData + 3; height: width; radius: width / 2
                            color: config.penWidth === widthItem.modelData ? main.palette.highlightedText : bar.textColor
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: config.penWidth = widthItem.modelData
                        }
                    }
                }
                }
            }
        }

        // Recording options: format, frame rate, sound.
        Box {
            id: optBox
            height: bar.boxHeight
            visible: !bar.frozen && !bar.recording // only while setting up a take
            anchors.verticalCenter: parent.verticalCenter
            contentItem: RowLayout {
                spacing: 4
                BarCombo {
                    tip: KI18n.i18nc("@info:tooltip", "File format")
                    model: [{ text: "MP4", value: "mp4" }, { text: "WebM", value: "webm" }, { text: "GIF", value: "gif" }, { text: "WebP", value: "webp" }]
                    current: config.format
                    onPicked: value => config.format = value
                }
                BarCombo {
                    tip: bar.noAudio ? KI18n.i18nc("@info:tooltip", "Frame rate (GIF and WebP: at most 30 fps)") : KI18n.i18nc("@info:tooltip", "Frame rate")
                    model: [24, 30, 60, 120].map(f => ({ text: KI18n.i18nc("@item:inlistbox frame rate", "%1 fps", f), value: f }))
                    current: config.fps
                    onPicked: value => config.fps = value
                }
                Separator { baseColor: bar.textColor }
                // Clear on/off switches for the audio sources.
                AudioToggle {
                    textOn: KI18n.i18nc("@action:button system sound recording", "Sound on")
                    textOff: KI18n.i18nc("@action:button system sound recording", "Sound off")
                    on: config.systemAudio && !bar.noAudio
                    iconOn: "audio-speakers-symbolic"
                    enabled: !bar.recording && !bar.busy && !bar.noAudio
                    onClicked: config.systemAudio = !config.systemAudio
                }
                AudioToggle {
                    Layout.leftMargin: 4
                    textOn: KI18n.i18nc("@action:button microphone recording", "Mic on")
                    textOff: KI18n.i18nc("@action:button microphone recording", "Mic off")
                    on: config.microphone && !bar.noAudio
                    iconOn: "audio-input-microphone"
                    enabled: !bar.recording && !bar.busy && !bar.noAudio
                    onClicked: config.microphone = !config.microphone
                }
                Separator { baseColor: bar.textColor }
                ToolButton {
                    // As much room on the right as the separator leaves on the left.
                    Layout.rightMargin: 6
                    icon.name: "configure"
                    tip: KI18n.i18nc("@info:tooltip", "Settings")
                    onClicked: bar.session.openSettings()
                }
            }
        }

        // Recording: start/stop, pause, time.
        Box {
            id: recBox
            height: bar.boxHeight
            visible: !bar.frozen
            anchors.verticalCenter: parent.verticalCenter
            contentItem: RowLayout {
                spacing: 0
                ToolButton {
                    icon.name: bar.recording ? "media-playback-stop" : "media-record"
                    tip: bar.recording ? KI18n.i18nc("@info:tooltip", "Stop and save") : KI18n.i18nc("@info:tooltip", "Start recording")
                    keys: bar.session?.shortcutText("record") ?? ""
                    enabled: !bar.busy
                    onClicked: bar.session.toggleRecording()
                }
                ToolButton {
                    icon.name: bar.session?.mode === Session.Paused ? "media-playback-start" : "media-playback-pause"
                    tip: bar.session?.mode === Session.Paused ? KI18n.i18nc("@info:tooltip", "Resume") : KI18n.i18nc("@info:tooltip", "Pause")
                    keys: bar.session?.shortcutText("pause") ?? ""
                    enabled: bar.recording
                    onClicked: bar.session.togglePause()
                }
                ToolButton {
                    icon.name: "edit-delete"
                    tip: bar.converting ? KI18n.i18nc("@info:tooltip", "Cancel and discard this take") : KI18n.i18nc("@info:tooltip", "Discard this take and start over")
                    enabled: bar.recording || bar.converting
                    onClicked: bar.session.retryRecording()
                }
                QQC2.ProgressBar {
                    visible: bar.converting
                    Layout.preferredWidth: 140
                    Layout.leftMargin: 8
                    value: bar.session?.convertProgress ?? 0
                    Accessible.name: KI18n.i18nc("@info recording is being converted", "Converting to %1", config.format.toUpperCase())
                }
                QQC2.Label {
                    visible: bar.converting
                    Layout.preferredWidth: percentMetrics.width
                    Layout.leftMargin: 8
                    horizontalAlignment: Text.AlignRight
                    text: KI18n.i18nc("@info conversion progress", "%1%", Math.floor((bar.session?.convertProgress ?? 0) * 100))
                    font.features: { "tnum": 1 }
                    color: bar.textColor
                    TextMetrics { id: percentMetrics; text: "100%"; font: timeLabel.font }
                }
                QQC2.Label {
                    id: timeLabel
                    visible: !bar.converting
                    // Fixed width, so the bar does not jitter while counting.
                    Layout.preferredWidth: Math.max(implicitWidth, timeMetrics.width)
                    Layout.leftMargin: 6
                    horizontalAlignment: Text.AlignHCenter
                    text: bar.busy ? KI18n.i18nc("@info recording is being saved", "Saving…") : (bar.session?.elapsed ?? "")
                    font.features: { "tnum": 1 }
                    color: bar.session?.mode === Session.Recording ? "#da4453" : bar.textColor
                    TextMetrics { id: timeMetrics; text: "00:00"; font: timeLabel.font }
                }
                Item { implicitWidth: 6 }
            }
        }

        Box {
            height: bar.boxHeight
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
                        icon.name: "configure"; tip: KI18n.i18nc("@info:tooltip", "Settings")
                        onClicked: bar.session.openSettings()
                    }
                    ToolButton {
                        icon.name: "media-record"; tip: KI18n.i18nc("@info:tooltip", "Record this area"); keys: KI18n.i18nc("@info:tooltip keyboard shortcut", "Ctrl+R")
                        onClicked: bar.session.record()
                    }
                    Separator { baseColor: bar.textColor }
                    ToolButton {
                        icon.name: "document-save-as"; tip: KI18n.i18nc("@info:tooltip", "Save…"); keys: KI18n.i18nc("@info:tooltip keyboard shortcut", "Ctrl+S")
                        onClicked: bar.session.saveAs()
                    }
                    ToolButton {
                        icon.name: "edit-copy"; tip: KI18n.i18nc("@info:tooltip", "Copy and close"); keys: KI18n.i18nc("@info:tooltip keyboard shortcut", "Enter, Esc")
                        onClicked: bar.session.copy()
                    }
                    ToolButton {
                        icon.name: "dialog-close"; tip: KI18n.i18nc("@info:tooltip", "Close without copying"); keys: KI18n.i18nc("@info:tooltip keyboard shortcut", "Ctrl+Q")
                        onClicked: bar.session.cancel()
                    }
                }

                // Recording controls.
                RowLayout {
                    id: recRow
                    visible: !bar.frozen
                    spacing: 0

                    ToolButton {
                        icon.name: "dialog-close"
                        tip: bar.recording ? KI18n.i18nc("@info:tooltip", "Stop, save and close") : KI18n.i18nc("@info:tooltip", "Close")
                        onClicked: bar.session.cancel()
                    }
                }
            }
        }
    }
}
