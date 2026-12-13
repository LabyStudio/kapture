import QtQuick
import QtQuick.Controls as QQC2
import org.kde.ki18n

// Icon-only button that shows its name and shortcut on hover. It never takes
// keyboard focus, so Esc and the other keys keep working on the overlay.
QQC2.ToolButton {
    id: button
    property string tip
    property string keys

    display: QQC2.AbstractButton.IconOnly
    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    icon.width: 22
    icon.height: 22

    QQC2.ToolTip.visible: hovered && button.tip.length > 0
    QQC2.ToolTip.delay: 350
    QQC2.ToolTip.text: button.keys.length > 0 ? KI18n.i18nc("@info:tooltip action name, then its keyboard shortcut", "%1   %2", button.tip, button.keys) : button.tip
}
