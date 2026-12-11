import QtQuick
import QtQuick.Layouts

// A thin vertical divider with even space on both sides.
Rectangle {
    property color baseColor: "white"
    Layout.leftMargin: 6
    Layout.rightMargin: 6
    Layout.alignment: Qt.AlignVCenter
    implicitWidth: 1
    implicitHeight: 22
    color: Qt.rgba(baseColor.r, baseColor.g, baseColor.b, 0.22)
}
