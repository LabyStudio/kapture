import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

// On/off switch for an audio source, readable at a glance:
// on  = filled with the accent colour, normal icon, label in full colour;
// off = no fill, muted (crossed-out) icon in the "negative" colour, dimmed label.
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

    background: Rectangle {
        radius: 4
        color: toggle.on ? Kirigami.Theme.highlightColor
            : toggle.hovered ? Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.1)
            : "transparent"
        border.width: 1
        border.color: toggle.on ? Kirigami.Theme.highlightColor
            : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.25)
        opacity: toggle.enabled ? 1 : 0.4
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
                    color: toggle.on ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.disabledTextColor
                }
                Rectangle {
                    visible: !toggle.on
                    anchors.centerIn: parent
                    width: 2.5; height: 24; radius: 1.25
                    rotation: -45
                    color: Kirigami.Theme.negativeTextColor
                    antialiasing: true
                }
            }
            QQC2.Label {
                anchors.verticalCenter: parent.verticalCenter
                text: toggle.label + (toggle.on ? " on" : " off")
                font.bold: toggle.on
                color: toggle.on ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.disabledTextColor
            }
        }
        opacity: toggle.enabled ? 1 : 0.4
    }

    QQC2.ToolTip.visible: hovered && tip.length > 0
    QQC2.ToolTip.delay: 350
    QQC2.ToolTip.text: tip
}
