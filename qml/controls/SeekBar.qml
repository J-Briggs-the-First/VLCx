import QtQuick
import QtQuick.Controls
import VLCx

// Thick seek bar (brief §2: "put the seek bar down here and make it a lot thicker").
// Click or drag to seek; hovering shows the time under the pointer.
Item {
    id: root

    property real position: 0          // 0..1 from the player
    property real length: 0            // ms, for the hover tooltip
    property bool enabledSeek: true
    property var timeFormatter: (ms) => ""  // supplied by the owner (VlcPlayer.formatTime)
    signal seekRequested(real position)

    readonly property bool dragging: mouse.pressed
    readonly property real shownPosition: dragging ? _dragPosition : position
    property real _dragPosition: 0

    implicitHeight: Theme.seekHeight
    implicitWidth: 200
    Accessible.role: Accessible.Slider
    Accessible.name: qsTr("Seek")

    Rectangle {
        id: well
        anchors.fill: parent
        radius: Theme.radiusSm
        color: Theme.video

        Rectangle {
            id: progress
            width: Math.max(0, Math.min(1, root.shownPosition)) * parent.width
            height: parent.height
            radius: Theme.radiusSm
            color: mouse.containsMouse || root.dragging ? Qt.lighter(Theme.track, 1.25) : Theme.track
        }

        Rectangle {
            id: handle
            visible: root.enabledSeek
            width: 4
            height: parent.height + 2
            anchors.verticalCenter: parent.verticalCenter
            x: Math.max(0, Math.min(parent.width - width, progress.width - width / 2))
            radius: 1
            color: Theme.handle
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        anchors.topMargin: -4      // a slightly taller hit area than the drawn bar
        anchors.bottomMargin: -4
        hoverEnabled: true
        enabled: root.enabledSeek
        cursorShape: Qt.PointingHandCursor
        preventStealing: true

        function fraction(x) { return Math.max(0, Math.min(1, x / width)) }

        onPressed: (e) => root._dragPosition = fraction(e.x)
        onPositionChanged: (e) => { if (pressed) root._dragPosition = fraction(e.x) }
        onReleased: (e) => root.seekRequested(fraction(e.x))
    }

    ToolTip {
        visible: mouse.containsMouse && root.length > 0
        x: Math.max(0, Math.min(root.width - width, mouse.mouseX - width / 2))
        y: -height - 6
        text: root.timeFormatter(mouse.fraction(mouse.mouseX) * root.length)
    }
}
