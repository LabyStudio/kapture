import QtQuick
import QtQuick.Controls as QQC2

// The rounded panel all of Glint's floating controls sit in.
QQC2.Control {
    id: box
    padding: 4
    hoverEnabled: true
    background: Rectangle {
        color: box.palette.window
        border.color: Qt.rgba(box.palette.windowText.r, box.palette.windowText.g, box.palette.windowText.b, 0.2)
        radius: 6
    }
}
