import QtQuick
import QtQuick.Controls
import QtQuick.Shapes
import VLCx

// Volume as a full cone (brief §2: VLC's wedge "looks like a deformed cone, so let's make it a full cone").
// A horizontal traffic cone: narrow tip on the left, wide base on the right, with the classic
// white band. The filled part uses the accent colour.
Item {
    id: root

    property int volume: 100
    property int maxVolume: 125
    property bool muted: false
    signal volumeRequested(int volume)

    implicitWidth: 56
    implicitHeight: 18
    Accessible.role: Accessible.Slider
    Accessible.name: qsTr("Volume")

    readonly property real fraction: Math.max(0, Math.min(1, volume / maxVolume))

    component ConeShape: Shape {
        id: cone
        property color fill
        property color band
        width: root.width
        height: root.height
        antialiasing: true
        // Body: tip at the left middle, base on the right, slightly rounded at the base corners.
        ShapePath {
            strokeWidth: -1
            fillColor: cone.fill
            startX: 0; startY: cone.height * 0.42
            PathLine { x: cone.width - 4; y: 1 }
            PathQuad { x: cone.width; y: 4; controlX: cone.width; controlY: 1 }
            PathLine { x: cone.width; y: cone.height - 4 }
            PathQuad { x: cone.width - 4; y: cone.height - 1; controlX: cone.width; controlY: cone.height - 1 }
            PathLine { x: 0; y: cone.height * 0.58 }
        }
        // Reflective band, like the stripe on a traffic cone: a slice between two x positions,
        // following the cone's top and bottom edges.
        function topY(x) { return cone.height * 0.42 - (cone.height * 0.42 - 1) * x / (cone.width - 4) }
        function bottomY(x) { return cone.height * 0.58 + (cone.height * 0.42 - 1) * x / (cone.width - 4) }
        readonly property real bandStart: cone.width * 0.50
        readonly property real bandEnd: cone.width * 0.66
        ShapePath {
            strokeWidth: -1
            fillColor: cone.band
            startX: cone.bandStart; startY: cone.topY(cone.bandStart)
            PathLine { x: cone.bandEnd; y: cone.topY(cone.bandEnd) }
            PathLine { x: cone.bandEnd; y: cone.bottomY(cone.bandEnd) }
            PathLine { x: cone.bandStart; y: cone.bottomY(cone.bandStart) }
        }
    }

    // Empty cone
    ConeShape {
        fill: Theme.video
        band: Theme.track
    }

    // Filled part, clipped to the current volume
    Item {
        width: root.width * root.fraction
        height: root.height
        clip: true
        ConeShape {
            fill: root.muted ? Theme.track : Theme.accent
            band: root.muted ? Theme.raised : Qt.lighter(Theme.accent, 1.6)
        }
    }

    // 100 % marker
    Rectangle {
        x: root.width * (100 / root.maxVolume) - 0.5
        width: 1
        height: root.height
        color: Theme.textMuted
        opacity: 0.5
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        anchors.margins: -4
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        preventStealing: true

        function request(x) {
            const f = Math.max(0, Math.min(1, (x - 4) / root.width))
            root.volumeRequested(Math.round(f * root.maxVolume))
        }
        onPressed: (e) => request(e.x)
        onPositionChanged: (e) => { if (pressed) request(e.x) }
        onWheel: (w) => root.volumeRequested(root.volume + (w.angleDelta.y > 0 ? 5 : -5))
    }

    ToolTip {
        visible: mouse.containsMouse || mouse.pressed
        y: -height - 6
        text: root.muted ? qsTr("Muted") : root.volume + " %"
    }
}
