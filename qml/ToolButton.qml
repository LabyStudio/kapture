import QtQuick
import QtQuick.Controls as QQC2

// Icon-only button that shows its name and shortcut on hover. It never takes
// keyboard focus, so Esc and the other keys keep working on the overlay.
QQC2.ToolButton {
    property string tip
    property string keys

    display: QQC2.AbstractButton.IconOnly
    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    icon.width: 22
    icon.height: 22

    QQC2.ToolTip.visible: hovered && tip.length > 0
    QQC2.ToolTip.delay: 350
    QQC2.ToolTip.text: keys.length > 0 ? tip + "   " + keys : tip
}
