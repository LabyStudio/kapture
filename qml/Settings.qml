import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.kirigamiaddons.delegates as Delegates

// Kapture's settings, laid out like System Settings: pages in a sidebar on the
// left, each page made of FormCard groups. Every change applies at once.
QQC2.ApplicationWindow {
    id: window
    title: "Settings"
    width: 900
    height: 640
    minimumWidth: 720
    minimumHeight: 480

    // [{ value, text }] audio inputs; filled in by C++ when PipeWire answers.
    property var micDevices: []
    // [{ label, keys }] for the global shortcuts; filled in by C++ on open.
    property var shortcuts: []
    property alias page: nav.currentIndex
    readonly property bool hasAudio: config.format === "mp4" || config.format === "webm"

    Shortcut {
        sequences: [StandardKey.Cancel, StandardKey.Close]
        onActivated: window.close()
    }

    readonly property var pages: [
        { name: "General", icon: "configure", sub: "Windows, colours" },
        { name: "Screenshots", icon: "camera-photo", sub: "Saving, cursor, drawing" },
        { name: "Recording", icon: "media-record", sub: "Saving, format, sound" },
        { name: "Shortcuts", icon: "preferences-desktop-keyboard-shortcut", sub: "Global and overlay keys" },
        { name: "About", icon: "help-about", sub: "Version and info" }
    ]

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ---------------------------------------------------------- sidebar
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 240
            Kirigami.Theme.colorSet: Kirigami.Theme.View
            Kirigami.Theme.inherit: false
            color: Kirigami.Theme.backgroundColor

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                RowLayout {
                    Layout.margins: Kirigami.Units.largeSpacing * 2
                    Layout.bottomMargin: Kirigami.Units.largeSpacing
                    spacing: Kirigami.Units.largeSpacing
                    Kirigami.Icon {
                        source: "de.labystudio.kapture"
                        implicitWidth: Kirigami.Units.iconSizes.medium
                        implicitHeight: Kirigami.Units.iconSizes.medium
                    }
                    Kirigami.Heading {
                        text: "Kapture"
                        level: 2
                    }
                }

                ListView {
                    id: nav
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: window.pages
                    currentIndex: 0
                    keyNavigationEnabled: true
                    focus: true
                    delegate: Delegates.RoundedItemDelegate {
                        required property var modelData
                        required property int index
                        width: ListView.view.width
                        icon.name: modelData.icon
                        text: modelData.name
                        highlighted: ListView.isCurrentItem
                        onClicked: nav.currentIndex = index
                        contentItem: RowLayout {
                            spacing: Kirigami.Units.largeSpacing
                            Kirigami.Icon {
                                source: modelData.icon
                                implicitWidth: Kirigami.Units.iconSizes.smallMedium
                                implicitHeight: Kirigami.Units.iconSizes.smallMedium
                            }
                            ColumnLayout {
                                spacing: 0
                                Layout.fillWidth: true
                                QQC2.Label {
                                    Layout.fillWidth: true
                                    text: modelData.name
                                    elide: Text.ElideRight
                                }
                                QQC2.Label {
                                    Layout.fillWidth: true
                                    text: modelData.sub
                                    elide: Text.ElideRight
                                    font: Kirigami.Theme.smallFont
                                    opacity: 0.7
                                }
                            }
                        }
                    }
                }
            }
        }

        Kirigami.Separator { Layout.fillHeight: true }

        // ---------------------------------------------------------- pages
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: nav.currentIndex

            // General ---------------------------------------------------
            FormCard.FormCardPage {
                PageTitle { text: "General"; sub: "For screenshots and recordings alike." }

                FormCard.FormHeader { title: "Windows" }
                FormCard.FormCard {
                    FormCard.FormSwitchDelegate {
                        icon.name: "window"
                        text: "Leave out the title bar"
                        description: "A selected window is captured without its title bar and borders. Recordings then keep the window's position from when you start; moving the window during a recording is not followed."
                        checked: !config.windowFrame
                        onToggled: config.windowFrame = !checked
                    }
                }

                FormCard.FormHeader { title: "Appearance" }
                FormCard.FormCard {
                    FormCard.AbstractFormDelegate {
                        background: null
                        contentItem: ColumnLayout {
                            spacing: Kirigami.Units.largeSpacing
                            RowLayout {
                                spacing: Kirigami.Units.largeSpacing
                                Kirigami.Icon {
                                    source: "color-management"
                                    implicitWidth: Kirigami.Units.iconSizes.smallMedium
                                    implicitHeight: Kirigami.Units.iconSizes.smallMedium
                                }
                                ColumnLayout {
                                    spacing: 0
                                    Layout.fillWidth: true
                                    QQC2.Label { text: "Selection colour" }
                                    QQC2.Label {
                                        Layout.fillWidth: true
                                        wrapMode: Text.Wrap
                                        font: Kirigami.Theme.smallFont
                                        color: Kirigami.Theme.disabledTextColor
                                        text: "The outline and handles of the selected area. The system accent colour follows your Plasma colours."
                                    }
                                }
                            }
                            Flow {
                                Layout.fillWidth: true
                                Layout.leftMargin: Kirigami.Units.iconSizes.smallMedium + Kirigami.Units.largeSpacing
                                spacing: Kirigami.Units.smallSpacing
                                Repeater {
                                    // "" = system accent; then Plasma's accent colours and white.
                                    model: ["", "#e93a9a", "#e93d58", "#e9643a", "#e8cb2d", "#3dd425", "#00d3b8", "#3daee9", "#b875dc", "#926ee4", "#ffffff"]
                                    delegate: Swatch {
                                        required property string modelData
                                        fill: modelData === "" ? systemAccent : modelData
                                        current: modelData === "" ? config.outlineColor === ""
                                            : config.outlineColor !== "" && Qt.colorEqual(config.outlineColor, modelData)
                                        symbol: modelData === "" ? "start-here-kde-plasma-symbolic" : ""
                                        tip: modelData === "" ? "System accent colour (default)" : ""
                                        onClicked: config.outlineColor = modelData
                                    }
                                }
                                QQC2.Button {
                                    text: "Custom…"
                                    icon.name: "color-picker"
                                    onClicked: {
                                        outlineDialog.selectedColor = config.outlineColor !== "" ? config.outlineColor : systemAccent;
                                        outlineDialog.open();
                                    }
                                }
                            }
                        }
                    }
                }
                ColorDialog {
                    id: outlineDialog
                    title: "Selection colour"
                    onAccepted: config.outlineColor = selectedColor.toString()
                }
            }

            // Screenshots -----------------------------------------------
            FormCard.FormCardPage {
                PageTitle { text: "Screenshots"; sub: "How screenshots are taken and saved." }

                FormCard.FormHeader { title: "Saving" }
                FormCard.FormCard {
                    FormCard.FormFolderDelegate {
                        label: "Folder"
                        icon.name: "folder-pictures"
                        description: "Where the save dialog starts for screenshots."
                        currentFolder: "file://" + config.screenshotDir
                        onAccepted: config.screenshotDir = config.urlToPath(selectedFolder)
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormTextFieldDelegate {
                        label: "File name"
                        text: config.screenshotPattern
                        onTextEdited: if (text.length > 0) config.screenshotPattern = text
                    }
                    FormCard.FormTextDelegate {
                        icon.name: "document-preview"
                        text: (config.screenshotPattern, config.newFileName(false)) + ".png"
                        description: "yyyy MM dd HH mm ss become the date and time; text in 'single quotes' stays as it is."
                    }
                }

                FormCard.FormHeader { title: "Capture" }
                FormCard.FormCard {
                    FormCard.FormSwitchDelegate {
                        icon.name: "input-mouse"
                        text: "Include the mouse cursor"
                        description: "Applies from the next screenshot."
                        checked: config.screenshotCursor
                        onToggled: config.screenshotCursor = checked
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormSwitchDelegate {
                        icon.name: "edit-copy"
                        text: "Also copy when saving"
                        description: "Saving a screenshot also puts it on the clipboard. Esc and Enter always copy."
                        checked: config.copyOnSave
                        onToggled: config.copyOnSave = checked
                    }
                }

                FormCard.FormHeader { title: "Drawing" }
                FormCard.FormCard {
                    FormCard.AbstractFormDelegate {
                        background: null
                        contentItem: RowLayout {
                            spacing: Kirigami.Units.largeSpacing
                            Kirigami.Icon {
                                source: "color-management"
                                implicitWidth: Kirigami.Units.iconSizes.smallMedium
                                implicitHeight: Kirigami.Units.iconSizes.smallMedium
                            }
                            QQC2.Label { text: "Colour"; Layout.fillWidth: true }
                            Repeater {
                                model: ["#ff3b30", "#ff9500", "#ffcc00", "#34c759", "#0a84ff", "#af52de", "#ffffff", "#000000"]
                                delegate: Swatch {
                                    required property string modelData
                                    fill: modelData
                                    current: Qt.colorEqual(config.penColor, modelData)
                                    onClicked: config.penColor = modelData
                                }
                            }
                        }
                    }
                    FormCard.FormDelegateSeparator {}
                    ComboRow {
                        iconName: "draw-freehand"
                        label: "Line width"
                        model: [{ text: "Thin", value: 2 }, { text: "Medium", value: 4 }, { text: "Thick", value: 8 }]
                        current: config.penWidth
                        onPicked: value => config.penWidth = value
                    }
                }
            }

            // Recording -------------------------------------------------
            FormCard.FormCardPage {
                PageTitle { text: "Recording"; sub: "Changes apply from the next recording." }

                FormCard.FormHeader { title: "Saving" }
                FormCard.FormCard {
                    FormCard.FormFolderDelegate {
                        label: "Folder"
                        icon.name: "folder-videos"
                        description: "Where the save dialog starts for recordings."
                        currentFolder: "file://" + config.recordingDir
                        onAccepted: config.recordingDir = config.urlToPath(selectedFolder)
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormTextFieldDelegate {
                        label: "File name"
                        text: config.recordingPattern
                        onTextEdited: if (text.length > 0) config.recordingPattern = text
                    }
                    FormCard.FormTextDelegate {
                        icon.name: "document-preview"
                        text: (config.recordingPattern, config.newFileName(true)) + "." + config.format
                        description: "yyyy MM dd HH mm ss become the date and time; text in 'single quotes' stays as it is."
                    }
                }

                FormCard.FormHeader { title: "Format" }
                FormCard.FormCard {
                    Repeater {
                        model: [
                            { value: "mp4", text: "MP4", description: "H.264, encoded on the graphics card. Small files that play everywhere." },
                            { value: "webm", text: "WebM", description: "VP9, encoded on the CPU. Smaller files, more CPU load." },
                            { value: "gif", text: "GIF", description: "For chats and docs. No sound, at most 30 fps, large files." },
                            { value: "webp", text: "Animated WebP", description: "No sound, at most 30 fps, much smaller than GIF." }
                        ]
                        delegate: FormCard.FormRadioDelegate {
                            required property var modelData
                            text: modelData.text
                            description: modelData.description
                            checked: config.format === modelData.value
                            onToggled: if (checked) config.format = modelData.value
                        }
                    }
                }

                FormCard.FormHeader { title: "Video" }
                FormCard.FormCard {
                    ComboRow {
                        iconName: "speedometer"
                        label: "Frame rate"
                        description: config.format === "gif" || config.format === "webp" ? "GIF and WebP are limited to 30 fps." : ""
                        model: [{ text: "24 fps", value: 24 }, { text: "30 fps", value: 30 }, { text: "60 fps", value: 60 }, { text: "120 fps", value: 120 }]
                        current: config.fps
                        onPicked: value => config.fps = value
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormSliderDelegate {
                        label: "Quality"
                        valueText: config.quality + " %"
                        from: 0; to: 100; stepSize: 5
                        value: config.quality
                        onMoved: config.quality = value
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormSwitchDelegate {
                        icon.name: "input-mouse"
                        text: "Include the mouse cursor"
                        checked: config.recordCursor
                        onToggled: config.recordCursor = checked
                    }
                }

                FormCard.FormHeader { title: "Sound" }
                FormCard.FormCard {
                    FormCard.FormSwitchDelegate {
                        icon.name: "audio-speakers-symbolic"
                        text: "Record system sound"
                        description: window.hasAudio ? "Everything you hear: games, videos, calls." : "Not available for GIF and WebP."
                        enabled: window.hasAudio
                        checked: config.systemAudio && window.hasAudio
                        onToggled: config.systemAudio = checked
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormSwitchDelegate {
                        icon.name: "audio-input-microphone"
                        text: "Record the microphone"
                        description: window.hasAudio ? "Your voice, from the microphone chosen below." : "Not available for GIF and WebP."
                        enabled: window.hasAudio
                        checked: config.microphone && window.hasAudio
                        onToggled: config.microphone = checked
                    }
                    FormCard.FormDelegateSeparator {}
                    ComboRow {
                        enabled: window.hasAudio && config.microphone
                        iconName: "audio-input-microphone-symbolic"
                        label: "Microphone"
                        description: "The input device to record."
                        model: [{ text: "System default", value: "" }].concat(window.micDevices)
                        current: config.micDevice
                        onPicked: value => config.micDevice = value
                    }
                }
            }

            // Shortcuts -------------------------------------------------
            FormCard.FormCardPage {
                PageTitle { text: "Shortcuts"; sub: "Global shortcuts work everywhere, also in games." }

                FormCard.FormHeader { title: "Global" }
                FormCard.FormCard {
                    Repeater {
                        model: window.shortcuts
                        delegate: ColumnLayout {
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            spacing: 0
                            FormCard.FormDelegateSeparator { visible: index > 0 }
                            KeyRow { label: modelData.label; keys: modelData.keys }
                        }
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormButtonDelegate {
                        icon.name: "preferences-desktop-keyboard-shortcut"
                        text: "Change in System Settings…"
                        onClicked: config.openShortcutSettings()
                    }
                }

                FormCard.FormHeader { title: "In the screenshot overlay" }
                FormCard.FormCard {
                    Repeater {
                        model: [
                            { label: "Copy and close", keys: "Esc, Enter, double-click" },
                            { label: "Save…", keys: "Ctrl+S" },
                            { label: "Record the selection", keys: "Ctrl+R" },
                            { label: "Close without copying", keys: "Ctrl+Q" },
                            { label: "Pen, arrow, rectangle, text, pixelate", keys: "P, A, R, T, X" },
                            { label: "Undo / redo", keys: "Ctrl+Z / Ctrl+Shift+Z" },
                            { label: "Move the selection (Shift: resize)", keys: "Arrow keys" },
                            { label: "Start over", keys: "Right click" }
                        ]
                        delegate: ColumnLayout {
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            spacing: 0
                            FormCard.FormDelegateSeparator { visible: index > 0 }
                            KeyRow { label: modelData.label; keys: modelData.keys }
                        }
                    }
                }
            }

            // About -----------------------------------------------------
            FormCard.FormCardPage {
                FormCard.FormCard {
                    Layout.topMargin: Kirigami.Units.gridUnit * 2
                    FormCard.AbstractFormDelegate {
                        background: null
                        contentItem: RowLayout {
                            spacing: Kirigami.Units.gridUnit
                            Kirigami.Icon {
                                source: "de.labystudio.kapture"
                                implicitWidth: Kirigami.Units.iconSizes.huge
                                implicitHeight: Kirigami.Units.iconSizes.huge
                            }
                            ColumnLayout {
                                spacing: Kirigami.Units.smallSpacing
                                Kirigami.Heading { text: "Kapture " + Qt.application.version; level: 1 }
                                QQC2.Label {
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                    text: "Fast screenshots and screen recordings for KDE Plasma."
                                }
                            }
                        }
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormTextDelegate {
                        icon.name: "folder-text"
                        text: "Settings file"
                        description: "~/.config/kapture/kapture.conf"
                    }
                }
            }
        }
    }

    // A page's big title and one-line explanation.
    component PageTitle: ColumnLayout {
        property alias text: heading.text
        property alias sub: subLabel.text
        Layout.fillWidth: true
        Layout.maximumWidth: Kirigami.Units.gridUnit * 30
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: Kirigami.Units.largeSpacing * 2
        spacing: Kirigami.Units.smallSpacing
        Kirigami.Heading { id: heading; level: 1 }
        QQC2.Label { id: subLabel; opacity: 0.7; Layout.fillWidth: true; wrapMode: Text.Wrap }
    }

    // A setting with a small drop-down on the right, sized to its choices.
    component ComboRow: FormCard.AbstractFormDelegate {
        id: comboRow
        property string iconName
        property string label
        property string description
        property var model: []
        property var current
        signal picked(var value)
        background: null
        Layout.fillWidth: true
        contentItem: RowLayout {
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Icon {
                source: comboRow.iconName
                implicitWidth: Kirigami.Units.iconSizes.smallMedium
                implicitHeight: Kirigami.Units.iconSizes.smallMedium
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing
                QQC2.Label { text: comboRow.label; Layout.fillWidth: true }
                QQC2.Label {
                    visible: text.length > 0
                    text: comboRow.description
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font: Kirigami.Theme.smallFont
                    color: Kirigami.Theme.disabledTextColor
                }
            }
            QQC2.ComboBox {
                textRole: "text"
                valueRole: "value"
                model: comboRow.model
                currentIndex: Math.max(0, comboRow.model.findIndex(m => m.value === comboRow.current))
                onActivated: comboRow.picked(currentValue)
            }
        }
    }

    // A colour to pick: a dot, and an accent ring with a gap around it when chosen.
    component Swatch: Item {
        id: sw
        property color fill
        property bool current
        property string symbol
        property string tip
        signal clicked()
        implicitWidth: 30; implicitHeight: 30
        Layout.preferredWidth: 30; Layout.preferredHeight: 30
        Layout.alignment: Qt.AlignVCenter
        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: "transparent"
            border.width: 2
            border.color: sw.current ? systemAccent
                : swArea.containsMouse ? Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.4)
                : "transparent"
        }
        Rectangle {
            anchors.centerIn: parent
            width: 22; height: 22; radius: 11
            color: sw.fill
            border.width: 1
            border.color: Qt.rgba(0.5, 0.5, 0.5, 0.8)
            Kirigami.Icon {
                visible: sw.symbol.length > 0
                anchors.centerIn: parent
                width: 14; height: 14
                source: sw.symbol
                Kirigami.Theme.inherit: false
                Kirigami.Theme.colorSet: Kirigami.Theme.Complementary
            }
        }
        MouseArea {
            id: swArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: sw.clicked()
        }
        QQC2.ToolTip.visible: tip.length > 0 && swArea.containsMouse
        QQC2.ToolTip.delay: 350
        QQC2.ToolTip.text: tip
    }

    // One shortcut: what it does on the left, its keys as key caps on the right.
    component KeyRow: FormCard.AbstractFormDelegate {
        property string label
        property string keys
        background: null
        Layout.fillWidth: true
        contentItem: RowLayout {
            spacing: Kirigami.Units.largeSpacing
            QQC2.Label { text: label; Layout.fillWidth: true; elide: Text.ElideRight }
            Repeater {
                model: keys.length > 0 ? keys.split(", ") : ["Not set"]
                delegate: Rectangle {
                    required property string modelData
                    implicitWidth: capLabel.implicitWidth + Kirigami.Units.largeSpacing * 2
                    implicitHeight: capLabel.implicitHeight + Kirigami.Units.smallSpacing * 2
                    radius: Kirigami.Units.cornerRadius
                    color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.08)
                    border.width: 1
                    border.color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.2)
                    QQC2.Label {
                        id: capLabel
                        anchors.centerIn: parent
                        text: parent.modelData
                        font: Kirigami.Theme.smallFont
                        opacity: parent.modelData === "Not set" ? 0.6 : 1
                    }
                }
            }
        }
    }
}
