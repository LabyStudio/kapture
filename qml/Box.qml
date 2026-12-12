import QtQuick
import QtQuick.Controls as QQC2

// The rounded panel all of Kapture's floating controls sit in.
QQC2.Control {
    id: box
    padding: 4
    hoverEnabled: true
    background: Rectangle {
        color: box.palette.window
        border.color: Qt.rgba(box.palette.windowText.r, box.palette.windowText.g, box.palette.windowText.b, 0.2)
        radius: 6
        // Swallow every click on the panel itself (gaps, dividers, disabled
        // buttons), so it never reaches the screen below and picks a window.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            hoverEnabled: true
            onWheel: wheel => wheel.accepted = true
        }
    }
}
