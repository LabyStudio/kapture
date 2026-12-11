import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import Glint

// One monitor's part of a Glint session. All session geometry is global;
// local() maps it into this monitor.
Item {
    id: root

    required property OverlayWindow overlay
    readonly property Session session: overlay.session
    readonly property rect screenRect: overlay.screenRect
    readonly property bool active: session !== null
    readonly property bool frozen: session?.frozen ?? false
    // The system accent colour (Breeze blue by default), like every Plasma control.
    readonly property color accent: Kirigami.Theme.highlightColor
    readonly property color recordColor: session?.mode === Session.Paused ? "#f67400" : "#da4453"

    width: overlay.width
    height: overlay.height
    focus: true

    function local(r) {
        return Qt.rect(r.x - screenRect.x, r.y - screenRect.y, r.width, r.height);
    }
    readonly property bool onSelectionScreen: session !== null && session.selectionScreen.x === screenRect.x
        && session.selectionScreen.y === screenRect.y
    function globalPoint(x, y) {
        return Qt.point(x + screenRect.x, y + screenRect.y);
    }

    readonly property rect sel: session ? local(session.selection) : Qt.rect(0, 0, 0, 0)
    // The bright area: the selection, or while picking the window under the cursor.
    readonly property rect bright: !session ? Qt.rect(0, 0, 0, 0) : session.hasSelection ? sel : local(session.hoverRect)

    Keys.onPressed: event => {
        if (active && session.key(event.key, event.modifiers))
            event.accepted = true;
    }

    Connections {
        target: root.overlay
        function onActiveChanged() {
            if (root.overlay.active)
                root.forceActiveFocus();
        }
    }

    // ------------------------------------------------------------ frozen desktop

    ScreenImage {
        anchors.fill: parent
        image: root.overlay.image
        visible: root.frozen
    }

    Item {
        id: dim
        anchors.fill: parent
        visible: root.frozen
        readonly property color color: Qt.rgba(0, 0, 0, 0.45)
        readonly property real x1: Math.max(0, Math.min(width, root.bright.x))
        readonly property real y1: Math.max(0, Math.min(height, root.bright.y))
        readonly property real x2: Math.max(0, Math.min(width, root.bright.x + root.bright.width))
        readonly property real y2: Math.max(0, Math.min(height, root.bright.y + root.bright.height))

        Rectangle { color: dim.color; x: 0; y: 0; width: dim.width; height: dim.y1 }
        Rectangle { color: dim.color; x: 0; y: dim.y2; width: dim.width; height: dim.height - dim.y2 }
        Rectangle { color: dim.color; x: 0; y: dim.y1; width: dim.x1; height: dim.y2 - dim.y1 }
        Rectangle { color: dim.color; x: dim.x2; y: dim.y1; width: dim.width - dim.x2; height: dim.y2 - dim.y1 }
    }

    AnnotationLayer {
        session: root.session
        visible: root.frozen && (root.session?.hasSelection ?? false)
        // Only the selected part: keeps every redraw small.
        x: Math.max(0, root.sel.x)
        y: Math.max(0, root.sel.y)
        width: Math.max(0, Math.min(root.width, root.sel.x + root.sel.width) - x)
        height: Math.max(0, Math.min(root.height, root.sel.y + root.sel.height) - y)
        origin: root.globalPoint(x, y)
    }

    // ------------------------------------------------------------ outline + handles

    // Hover highlight while picking.
    Rectangle {
        visible: root.active && root.session?.mode === Session.Picking && !root.session?.hasSelection
        x: root.bright.x; y: root.bright.y; width: root.bright.width; height: root.bright.height
        color: "transparent"
        border.color: root.accent
        border.width: 2
    }

    // The selection outline sits just outside the selection, so it never
    // covers (or gets recorded into) the selected pixels.
    Rectangle {
        readonly property int w: root.active && root.session?.recordingMode ? 3 : 2
        visible: root.active && (root.session?.hasSelection ?? false)
        x: root.sel.x - w; y: root.sel.y - w
        width: root.sel.width + 2 * w; height: root.sel.height + 2 * w
        color: "transparent"
        border.width: w
        border.color: !root.active ? root.accent
            : (root.session?.mode === Session.Recording || root.session?.mode === Session.Paused) ? root.recordColor
            : root.accent
    }

    Repeater {
        model: root.active && root.session?.adjustable && !root.session?.dragging ? 8 : 0
        delegate: Rectangle {
            required property int index
            readonly property real fx: [0, 0.5, 1, 1, 1, 0.5, 0, 0][index]
            readonly property real fy: [0, 0, 0, 0.5, 1, 1, 1, 0.5][index]
            width: 10; height: 10; radius: 5
            x: root.sel.x + fx * root.sel.width - width / 2 + (fx - 0.5) * 6
            y: root.sel.y + fy * root.sel.height - height / 2 + (fy - 0.5) * 6
            color: root.accent
            border.color: "white"
            border.width: 1.5
        }
    }

    // Size while selecting.
    Rectangle {
        visible: root.frozen && (root.session?.hasSelection ?? false) && (root.session?.dragging || root.session?.mode === Session.Editing)
            && sizeLabel.text.length > 0 && root.onSelectionScreen
        x: Math.max(4, Math.min(root.width - width - 4, root.sel.x))
        y: root.sel.y - height - 8 >= 4 ? root.sel.y - height - 8 : root.sel.y + 6
        width: sizeLabel.implicitWidth + 12; height: sizeLabel.implicitHeight + 6
        radius: 4
        color: Qt.rgba(0, 0, 0, 0.7)
        Text {
            id: sizeLabel
            anchors.centerIn: parent
            color: "white"
            font.pixelSize: 12
            text: root.active ? root.session?.sizeText : ""
        }
    }

    // ------------------------------------------------------------ input

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: root.active ? root.session?.cursorShape : Qt.CrossCursor
        enabled: root.active

        onEntered: root.session.hover(root.globalPoint(mouseX, mouseY))
        onPressed: event => {
            if (root.session?.textEditing) {
                textEditor.commit();
                return;
            }
            root.forceActiveFocus();
            root.session.press(root.globalPoint(event.x, event.y), event.button, event.modifiers);
        }
        onPositionChanged: event => {
            if (pressed)
                root.session.move(root.globalPoint(event.x, event.y));
            else
                root.session.hover(root.globalPoint(event.x, event.y));
        }
        onReleased: event => root.session.release(root.globalPoint(event.x, event.y))
        onDoubleClicked: event => root.session.doubleClick(root.globalPoint(event.x, event.y))
    }

    // Text tool: type where you clicked; Enter commits, Shift+Enter breaks the line.
    TextEdit {
        id: textEditor
        readonly property point pos: root.active ? Qt.point(root.session?.textPos.x - root.screenRect.x, root.session?.textPos.y - root.screenRect.y) : Qt.point(0, 0)
        visible: root.active && (root.session?.textEditing ?? false) && pos.x >= 0 && pos.y >= 0 && pos.x < root.width && pos.y < root.height
        x: pos.x; y: pos.y
        color: config.penColor
        font.pixelSize: 10 + config.penWidth * 3.5
        font.bold: true
        cursorVisible: true
        selectByMouse: false

        function commit() {
            root.session.commitText(text);
            text = "";
            root.forceActiveFocus();
        }
        onVisibleChanged: if (visible) forceActiveFocus()
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Escape) {
                text = "";
                root.session.cancelText();
                root.forceActiveFocus();
                event.accepted = true;
            } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && !(event.modifiers & Qt.ShiftModifier)) {
                commit();
                event.accepted = true;
            }
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            z: -1
            color: "transparent"
            border.color: root.accent
            border.width: 1
            visible: parent.text.length === 0
        }
    }

    // ------------------------------------------------------------ toolbar

    Toolbar {
        id: toolbar
        session: root.session
        readonly property rect r: root.active ? root.local(root.session?.toolbarRect) : Qt.rect(0, 0, 0, 0)
        x: r.x; y: r.y
        visible: root.active && r.width > 0 && r.x + r.width / 2 >= 0 && r.x + r.width / 2 < root.width
            && r.y + r.height / 2 >= 0 && r.y + r.height / 2 < root.height
        onImplicitWidthChanged: report()
        onImplicitHeightChanged: report()
        onSessionChanged: report()
        function report() {
            if (session)
                session.toolbarSize = Qt.size(implicitWidth, implicitHeight);
        }
    }

    // Move knob: while recording the inside of the area clicks through, so
    // this round button is the handle to drag the area around.
    Rectangle {
        id: grip
        readonly property rect r: root.session ? root.local(root.session.gripRect) : Qt.rect(0, 0, 0, 0)
        readonly property bool here: r.width > 0 && r.x + r.width > 0 && r.x < root.width && r.y + r.height > 0 && r.y < root.height
        // While dragging, the knob that took the press stays alive (hiding it
        // would cancel the drag), even after the area moved to another monitor.
        visible: here || gripArea.pressed
        opacity: here ? 1 : 0
        x: r.x; y: r.y; width: 30; height: 30
        radius: width / 2
        // Styled like the toolbar: window background, faint border, accent on hover.
        Kirigami.Theme.colorSet: Kirigami.Theme.Window
        Kirigami.Theme.inherit: false
        color: gripArea.pressed ? Qt.tint(Kirigami.Theme.backgroundColor, Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.35))
            : gripArea.containsMouse ? Qt.tint(Kirigami.Theme.backgroundColor, Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.15))
            : Kirigami.Theme.backgroundColor
        border.color: gripArea.containsMouse || gripArea.pressed ? root.accent
            : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.2)
        border.width: 1
        Kirigami.Icon {
            anchors.centerIn: parent
            width: 16; height: 16
            source: "transform-move"
            color: Kirigami.Theme.textColor
        }
        MouseArea {
            id: gripArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.SizeAllCursor
            onPressed: event => root.session.pressMove(root.globalPoint(grip.x + event.x, grip.y + event.y))
            onPositionChanged: event => { if (pressed) root.session.move(root.globalPoint(grip.x + event.x, grip.y + event.y)); }
            onReleased: event => root.session.release(root.globalPoint(grip.x + event.x, grip.y + event.y))
        }
        QQC2.ToolTip.visible: gripArea.containsMouse && !gripArea.pressed
        QQC2.ToolTip.delay: 350
        QQC2.ToolTip.text: "Drag to move"
    }

    // Options popup, anchored to the main bar: above it if there is room here,
    // otherwise below.
    OptionsBox {
        id: options
        session: root.session
        readonly property real barRight: toolbar.x + toolbar.mainBox.x + toolbar.mainBox.width
        visible: toolbar.visible && (root.session?.optionsOpen ?? false)
        x: Math.max(4, Math.min(root.width - width - 4, barRight - width))
        y: toolbar.y - height - 6 >= 0 ? toolbar.y - height - 6 : toolbar.y + toolbar.height + 6

        function report() {
            if (!root.session || !toolbar.visible)
                return;
            root.session.popupRect = visible ? Qt.rect(x + root.screenRect.x, y + root.screenRect.y, width, height) : Qt.rect(0, 0, 0, 0);
        }
        onVisibleChanged: report()
        onXChanged: report()
        onYChanged: report()
        onWidthChanged: report()
        onHeightChanged: report()
    }
}
