import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

// On/off switch for an audio source, readable at a glance:
// on  = faint accent tint and accent border, label in full colour;
// off = no fill, dimmed icon with a slash and dimmed label.
QQC2.AbstractButton {
    id: toggle
    property bool on
    property string label
    property string iconOn
    property string tip

    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    implicitHeight: 30
    implicitWidth: content.implicitWidth + 16

    Kirigami.Theme.colorSet: Kirigami.Theme.Button
    Kirigami.Theme.inherit: false

    // Like a checked Breeze tool button: faint accent tint + accent border when on.
    readonly property color accent: Kirigami.Theme.highlightColor
    readonly property color fg: Kirigami.Theme.textColor
    background: Rectangle {
        radius: 4
        color: toggle.on ? Qt.rgba(toggle.accent.r, toggle.accent.g, toggle.accent.b, toggle.hovered ? 0.3 : 0.2)
            : toggle.hovered ? Qt.rgba(toggle.fg.r, toggle.fg.g, toggle.fg.b, 0.08) : "transparent"
        border.width: 1
        border.color: toggle.on ? toggle.accent
            : toggle.hovered ? Qt.rgba(toggle.fg.r, toggle.fg.g, toggle.fg.b, 0.2) : "transparent"
    }

    contentItem: Item {
        Row {
            id: content
            anchors.centerIn: parent
            spacing: 6
            // Same icon in both states; "off" adds a red slash across it,
            // so it never depends on how the icon theme draws "muted".
            Item {
                anchors.verticalCenter: parent.verticalCenter
                width: 18; height: 18
                Kirigami.Icon {
                    anchors.fill: parent
                    source: toggle.iconOn
                    isMask: true
                    color: toggle.on ? toggle.fg : Kirigami.Theme.disabledTextColor
                }
                Rectangle {
                    visible: !toggle.on
                    anchors.centerIn: parent
                    width: 2.5; height: 24; radius: 1.25
                    rotation: -45
                    color: Kirigami.Theme.disabledTextColor
                    antialiasing: true
                }
            }
            QQC2.Label {
                id: stateLabel
                anchors.verticalCenter: parent.verticalCenter
                // As wide as the longer of "on"/"off", so the button never changes size.
                width: Math.ceil(Math.max(onText.advanceWidth, offText.advanceWidth))
                TextMetrics { id: onText; font: stateLabel.font; text: toggle.label + " on" }
                TextMetrics { id: offText; font: stateLabel.font; text: toggle.label + " off" }
                text: toggle.label + (toggle.on ? " on" : " off")
                color: toggle.on ? toggle.fg : Kirigami.Theme.disabledTextColor
            }
        }
        opacity: toggle.enabled ? 1 : 0.4
    }

    QQC2.ToolTip.visible: hovered && tip.length > 0
    QQC2.ToolTip.delay: 350
    QQC2.ToolTip.text: tip
}
