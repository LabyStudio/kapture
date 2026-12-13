pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.kirigamiaddons.delegates as Delegates
import org.kde.ki18n

// Kapture's settings, laid out like System Settings: pages in a sidebar on the
// left, each page made of FormCard groups. Every change applies at once.
QQC2.ApplicationWindow {
    id: window
    title: KI18n.i18nc("@title:window", "Settings")
    width: 900
    height: 640
    minimumWidth: 720
    minimumHeight: 480

    // [{ value, text }] audio inputs; filled in by C++ when PipeWire answers.
    property var micDevices: []
    // [{ label, keys: [string] }] for the global shortcuts; filled in by C++ on open.
    property var shortcuts: []
    property alias page: nav.currentIndex
    readonly property bool hasAudio: config.format === "mp4" || config.format === "webm"

    Shortcut {
        sequences: [StandardKey.Cancel, StandardKey.Close]
        onActivated: window.close()
    }

    readonly property var pages: [
        { name: KI18n.i18nc("@title settings page", "General"), icon: "configure", sub: KI18n.i18n("Windows, colours") },
        { name: KI18n.i18nc("@title settings page", "Screenshots"), icon: "camera-photo", sub: KI18n.i18n("Saving, cursor, drawing") },
        { name: KI18n.i18nc("@title settings page", "Recording"), icon: "media-record", sub: KI18n.i18n("Saving, format, sound") },
        { name: KI18n.i18nc("@title settings page", "Shortcuts"), icon: "preferences-desktop-keyboard-shortcut", sub: KI18n.i18n("Global and overlay keys") },
        { name: KI18n.i18nc("@title settings page", "About"), icon: "help-about", sub: KI18n.i18n("Version and info") }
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
                        id: navItem
                        required property var modelData
                        required property int index
                        width: ListView.view.width
                        icon.name: navItem.modelData.icon
                        text: navItem.modelData.name
                        highlighted: ListView.isCurrentItem
                        onClicked: nav.currentIndex = navItem.index
                        contentItem: RowLayout {
                            spacing: Kirigami.Units.largeSpacing
                            Kirigami.Icon {
                                source: navItem.modelData.icon
                                implicitWidth: Kirigami.Units.iconSizes.smallMedium
                                implicitHeight: Kirigami.Units.iconSizes.smallMedium
                            }
                            ColumnLayout {
                                spacing: 0
                                Layout.fillWidth: true
                                QQC2.Label {
                                    Layout.fillWidth: true
                                    text: navItem.modelData.name
                                    elide: Text.ElideRight
                                }
                                QQC2.Label {
                                    Layout.fillWidth: true
                                    text: navItem.modelData.sub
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
                PageTitle { text: KI18n.i18nc("@title settings page", "General"); sub: KI18n.i18n("For screenshots and recordings alike.") }

                FormCard.FormHeader { title: KI18n.i18nc("@title:group", "Windows") }
                FormCard.FormCard {
                    FormCard.FormSwitchDelegate {
                        icon.name: "window"
                        text: KI18n.i18n("Leave out the title bar")
                        description: KI18n.i18n("A selected window is captured without its title bar and borders. Recordings then keep the window's position from when you start; moving the window during a recording is not followed.")
                        checked: !config.windowFrame
                        onToggled: config.windowFrame = !checked
                    }
                }

                FormCard.FormHeader { title: KI18n.i18nc("@title:group", "Appearance") }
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
                                    QQC2.Label { text: KI18n.i18n("Selection colour") }
                                    QQC2.Label {
                                        Layout.fillWidth: true
                                        wrapMode: Text.Wrap
                                        font: Kirigami.Theme.smallFont
                                        color: Kirigami.Theme.disabledTextColor
                                        text: KI18n.i18n("The outline and handles of the selected area. The system accent colour follows your Plasma colours.")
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
                                        id: outlineSwatch
                                        required property string modelData
                                        fill: modelData === "" ? systemAccent : modelData
                                        current: modelData === "" ? config.outlineColor === ""
                                            : config.outlineColor !== "" && Qt.colorEqual(config.outlineColor, modelData)
                                        symbol: modelData === "" ? "start-here-kde-plasma-symbolic" : ""
                                        tip: modelData === "" ? KI18n.i18n("System accent colour (default)") : ""
                                        onClicked: config.outlineColor = outlineSwatch.modelData
                                    }
                                }
                                QQC2.Button {
                                    text: KI18n.i18nc("@action:button custom colour", "Custom…")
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
                    title: KI18n.i18nc("@title:window", "Selection colour")
                    onAccepted: config.outlineColor = selectedColor.toString()
                }
            }

            // Screenshots -----------------------------------------------
            FormCard.FormCardPage {
                PageTitle { text: KI18n.i18nc("@title settings page", "Screenshots"); sub: KI18n.i18n("How screenshots are taken and saved.") }

                FormCard.FormHeader { title: KI18n.i18nc("@title:group", "Saving") }
                FormCard.FormCard {
                    FormCard.FormFolderDelegate {
                        label: KI18n.i18n("Folder")
                        icon.name: "folder-pictures"
                        description: KI18n.i18n("Where the save dialog starts for screenshots.")
                        currentFolder: "file://" + config.screenshotDir
                        onAccepted: config.screenshotDir = config.urlToPath(selectedFolder)
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormTextFieldDelegate {
                        label: KI18n.i18n("File name")
                        text: config.screenshotPattern
                        onTextEdited: if (text.length > 0) config.screenshotPattern = text
                    }
                    FormCard.FormTextDelegate {
                        icon.name: "document-preview"
                        text: config.previewFileName(config.screenshotPattern, false) + ".png"
                        description: KI18n.i18n("yyyy MM dd HH mm ss become the date and time; text in 'single quotes' stays as it is.")
                    }
                }

                FormCard.FormHeader { title: KI18n.i18nc("@title:group", "Capture") }
                FormCard.FormCard {
                    FormCard.FormSwitchDelegate {
                        icon.name: "input-mouse"
                        text: KI18n.i18n("Include the mouse cursor")
                        description: KI18n.i18n("Applies from the next screenshot.")
                        checked: config.screenshotCursor
                        onToggled: config.screenshotCursor = checked
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormSwitchDelegate {
                        icon.name: "edit-copy"
                        text: KI18n.i18n("Also copy when saving")
                        description: KI18n.i18n("Saving a screenshot also puts it on the clipboard. Esc and Enter always copy.")
                        checked: config.copyOnSave
                        onToggled: config.copyOnSave = checked
                    }
                }

                FormCard.FormHeader { title: KI18n.i18nc("@title:group", "Drawing") }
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
                            QQC2.Label { text: KI18n.i18n("Colour"); Layout.fillWidth: true }
                            Repeater {
                                model: ["#ff3b30", "#ff9500", "#ffcc00", "#34c759", "#0a84ff", "#af52de", "#ffffff", "#000000"]
                                delegate: Swatch {
                                    id: penSwatch
                                    required property string modelData
                                    fill: modelData
                                    current: Qt.colorEqual(config.penColor, modelData)
                                    onClicked: config.penColor = penSwatch.modelData
                                }
                            }
                        }
                    }
                    FormCard.FormDelegateSeparator {}
                    ComboRow {
                        iconName: "draw-freehand"
                        label: KI18n.i18n("Line width")
                        model: [{ text: KI18n.i18nc("@item:inlistbox line width", "Thin"), value: 2 }, { text: KI18n.i18nc("@item:inlistbox line width", "Medium"), value: 4 }, { text: KI18n.i18nc("@item:inlistbox line width", "Thick"), value: 8 }]
                        current: config.penWidth
                        onPicked: value => config.penWidth = value
                    }
                }
            }

            // Recording -------------------------------------------------
            FormCard.FormCardPage {
                PageTitle { text: KI18n.i18nc("@title settings page", "Recording"); sub: KI18n.i18n("Changes apply from the next recording.") }

                FormCard.FormHeader { title: KI18n.i18nc("@title:group", "Saving") }
                FormCard.FormCard {
                    FormCard.FormFolderDelegate {
                        label: KI18n.i18n("Folder")
                        icon.name: "folder-videos"
                        description: KI18n.i18n("Where the save dialog starts for recordings.")
                        currentFolder: "file://" + config.recordingDir
                        onAccepted: config.recordingDir = config.urlToPath(selectedFolder)
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormTextFieldDelegate {
                        label: KI18n.i18n("File name")
                        text: config.recordingPattern
                        onTextEdited: if (text.length > 0) config.recordingPattern = text
                    }
                    FormCard.FormTextDelegate {
                        icon.name: "document-preview"
                        text: config.previewFileName(config.recordingPattern, true) + "." + config.format
                        description: KI18n.i18n("yyyy MM dd HH mm ss become the date and time; text in 'single quotes' stays as it is.")
                    }
                }

                FormCard.FormHeader { title: KI18n.i18nc("@title:group", "Format") }
                FormCard.FormCard {
                    Repeater {
                        model: [
                            { value: "mp4", text: "MP4", description: KI18n.i18n("H.264, encoded on the graphics card. Small files that play everywhere.") },
                            { value: "webm", text: "WebM", description: KI18n.i18n("VP9, encoded on the CPU. Smaller files, more CPU load.") },
                            { value: "gif", text: "GIF", description: KI18n.i18n("For chats and docs. No sound, at most 30 fps, large files.") },
                            { value: "webp", text: KI18n.i18n("Animated WebP"), description: KI18n.i18n("No sound, at most 30 fps, much smaller than GIF.") }
                        ]
                        delegate: FormCard.FormRadioDelegate {
                            id: formatItem
                            required property var modelData
                            text: modelData.text
                            description: modelData.description
                            checked: config.format === modelData.value
                            onToggled: if (checked) config.format = formatItem.modelData.value
                        }
                    }
                }

                FormCard.FormHeader { title: KI18n.i18nc("@title:group", "Video") }
                FormCard.FormCard {
                    ComboRow {
                        iconName: "speedometer"
                        label: KI18n.i18n("Frame rate")
                        description: config.format === "gif" || config.format === "webp" ? KI18n.i18n("GIF and WebP are limited to 30 fps.") : ""
                        model: [24, 30, 60, 120].map(f => ({ text: KI18n.i18nc("@item:inlistbox frame rate", "%1 fps", f), value: f }))
                        current: config.fps
                        onPicked: value => config.fps = value
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormSliderDelegate {
                        label: KI18n.i18n("Quality")
                        valueText: KI18n.i18nc("@label percentage", "%1 %", config.quality)
                        from: 0; to: 100; stepSize: 5
                        value: config.quality
                        onMoved: config.quality = value
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormSwitchDelegate {
                        icon.name: "input-mouse"
                        text: KI18n.i18n("Include the mouse cursor")
                        checked: config.recordCursor
                        onToggled: config.recordCursor = checked
                    }
                }

                FormCard.FormHeader { title: KI18n.i18nc("@title:group", "Sound") }
                FormCard.FormCard {
                    FormCard.FormSwitchDelegate {
                        icon.name: "audio-speakers-symbolic"
                        text: KI18n.i18n("Record system sound")
                        description: window.hasAudio ? KI18n.i18n("Everything you hear: games, videos, calls.") : KI18n.i18n("Not available for GIF and WebP.")
                        enabled: window.hasAudio
                        checked: config.systemAudio && window.hasAudio
                        onToggled: config.systemAudio = checked
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormSwitchDelegate {
                        icon.name: "audio-input-microphone"
                        text: KI18n.i18n("Record the microphone")
                        description: window.hasAudio ? KI18n.i18n("Your voice, from the microphone chosen below.") : KI18n.i18n("Not available for GIF and WebP.")
                        enabled: window.hasAudio
                        checked: config.microphone && window.hasAudio
                        onToggled: config.microphone = checked
                    }
                    FormCard.FormDelegateSeparator {}
                    ComboRow {
                        enabled: window.hasAudio && config.microphone
                        iconName: "audio-input-microphone-symbolic"
                        label: KI18n.i18n("Microphone")
                        description: KI18n.i18n("The input device to record.")
                        model: [{ text: KI18n.i18nc("@item:inlistbox microphone", "System default"), value: "" }].concat(window.micDevices)
                        current: config.micDevice
                        onPicked: value => config.micDevice = value
                    }
                }
            }

            // Shortcuts -------------------------------------------------
            FormCard.FormCardPage {
                PageTitle { text: KI18n.i18nc("@title settings page", "Shortcuts"); sub: KI18n.i18n("Global shortcuts work everywhere, also in games.") }

                FormCard.FormHeader { title: KI18n.i18nc("@title:group", "Global") }
                FormCard.FormCard {
                    Repeater {
                        model: window.shortcuts
                        delegate: ColumnLayout {
                            id: shortcutItem
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            spacing: 0
                            FormCard.FormDelegateSeparator { visible: shortcutItem.index > 0 }
                            KeyRow { label: shortcutItem.modelData.label; keys: shortcutItem.modelData.keys }
                        }
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormButtonDelegate {
                        icon.name: "preferences-desktop-keyboard-shortcut"
                        text: KI18n.i18nc("@action:button", "Change in System Settings…")
                        onClicked: config.openShortcutSettings()
                    }
                }

                FormCard.FormHeader { title: KI18n.i18nc("@title:group", "In the screenshot overlay") }
                FormCard.FormCard {
                    Repeater {
                        model: [
                            { label: KI18n.i18n("Copy and close"), keys: [KI18n.i18nc("@info keyboard shortcut", "Esc"), KI18n.i18nc("@info keyboard shortcut", "Enter"), KI18n.i18nc("@info mouse action", "double-click")] },
                            { label: KI18n.i18n("Save…"), keys: [KI18n.i18nc("@info keyboard shortcut", "Ctrl+S")] },
                            { label: KI18n.i18n("Record the selection"), keys: [KI18n.i18nc("@info keyboard shortcut", "Ctrl+R")] },
                            { label: KI18n.i18n("Close without copying"), keys: [KI18n.i18nc("@info keyboard shortcut", "Ctrl+Q")] },
                            // The tool keys are letters on the keyboard; they do not change with the language.
                            { label: KI18n.i18n("Pen, arrow, rectangle, text, pixelate"), keys: ["P", "A", "R", "T", "X"] },
                            { label: KI18n.i18n("Undo / redo"), keys: [KI18n.i18nc("@info keyboard shortcut", "Ctrl+Z / Ctrl+Shift+Z")] },
                            { label: KI18n.i18n("Move the selection (Shift: resize)"), keys: [KI18n.i18nc("@info keyboard shortcut", "Arrow keys")] },
                            { label: KI18n.i18n("Start over"), keys: [KI18n.i18nc("@info mouse action", "Right click")] }
                        ]
                        delegate: ColumnLayout {
                            id: overlayKeyItem
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            spacing: 0
                            FormCard.FormDelegateSeparator { visible: overlayKeyItem.index > 0 }
                            KeyRow { label: overlayKeyItem.modelData.label; keys: overlayKeyItem.modelData.keys }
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
                                Kirigami.Heading { text: KI18n.i18nc("@title app name and version", "Kapture %1", Qt.application.version); level: 1 }
                                QQC2.Label {
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                    text: KI18n.i18n("Fast screenshots and screen recordings for KDE Plasma.")
                                }
                            }
                        }
                    }
                    FormCard.FormDelegateSeparator {}
                    FormCard.FormTextDelegate {
                        icon.name: "folder-text"
                        text: KI18n.i18n("Settings file")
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
        QQC2.ToolTip.visible: sw.tip.length > 0 && swArea.containsMouse
        QQC2.ToolTip.delay: 350
        QQC2.ToolTip.text: sw.tip
    }

    // One shortcut: what it does on the left, its keys as key caps on the right.
    component KeyRow: FormCard.AbstractFormDelegate {
        id: keyRow
        property string label
        property list<string> keys
        readonly property bool unset: keys.length === 0
        background: null
        Layout.fillWidth: true
        contentItem: RowLayout {
            spacing: Kirigami.Units.largeSpacing
            QQC2.Label { text: keyRow.label; Layout.fillWidth: true; elide: Text.ElideRight }
            Repeater {
                model: keyRow.unset ? [KI18n.i18nc("@info no shortcut assigned", "Not set")] : keyRow.keys
                delegate: Rectangle {
                    id: cap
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
                        text: cap.modelData
                        font: Kirigami.Theme.smallFont
                        opacity: keyRow.unset ? 0.6 : 1
                    }
                }
            }
        }
    }
}
