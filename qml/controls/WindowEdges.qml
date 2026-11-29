import QtQuick
import QtQuick.Window
import VLCx

// Resizing for VLCx's own window frame: thin grab areas along the edges and larger ones in the corners
// hand the resize to the window manager (startSystemResize, so it works on X11 and Wayland), plus a
// hairline border so the window has an edge on dark desktops. Only while windowed.
Item {
    id: root

    property bool active: true
    readonly property int grip: 6
    readonly property int corner: 14

    anchors.fill: parent
    visible: active
    z: 1000

    Rectangle {   // hairline frame
        anchors.fill: parent
        color: "transparent"
        border.width: 1
        border.color: Theme.border
    }

    component Edge: MouseArea {
        required property int edges
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        onPressed: root.Window.window.startSystemResize(edges)
    }

    Edge { edges: Qt.LeftEdge;   cursorShape: Qt.SizeHorCursor; x: 0; y: root.grip; width: root.grip; height: root.height - 2 * root.grip }
    Edge { edges: Qt.RightEdge;  cursorShape: Qt.SizeHorCursor; x: root.width - root.grip; y: root.grip; width: root.grip; height: root.height - 2 * root.grip }
    Edge { edges: Qt.TopEdge;    cursorShape: Qt.SizeVerCursor; x: root.corner; y: 0; width: root.width - 2 * root.corner; height: root.grip / 2 }
    Edge { edges: Qt.BottomEdge; cursorShape: Qt.SizeVerCursor; x: root.corner; y: root.height - root.grip; width: root.width - 2 * root.corner; height: root.grip }
    Edge { edges: Qt.TopEdge | Qt.LeftEdge;     cursorShape: Qt.SizeFDiagCursor; x: 0; y: 0; width: root.corner; height: root.grip }
    Edge { edges: Qt.TopEdge | Qt.RightEdge;    cursorShape: Qt.SizeBDiagCursor; x: root.width - root.corner; y: 0; width: root.corner; height: root.grip }
    Edge { edges: Qt.BottomEdge | Qt.LeftEdge;  cursorShape: Qt.SizeBDiagCursor; x: 0; y: root.height - root.grip; width: root.corner; height: root.grip }
    Edge { edges: Qt.BottomEdge | Qt.RightEdge; cursorShape: Qt.SizeFDiagCursor; x: root.width - root.corner; y: root.height - root.grip; width: root.corner; height: root.grip }
}
