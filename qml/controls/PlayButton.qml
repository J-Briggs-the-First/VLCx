import QtQuick
import QtQuick.Controls
import VLCx

// The play button stays on the left and is a light rounded rectangle, not a circle
// (brief §2, "Player.png").
AbstractButton {
    id: root

    property bool playing: false

    implicitWidth: 40
    implicitHeight: 22
    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    opacity: enabled ? 1.0 : 0.35

    Accessible.name: playing ? qsTr("Pause") : qsTr("Play")
    ToolTip.visible: hovered
    ToolTip.delay: 600
    ToolTip.text: (playing ? qsTr("Pause") : qsTr("Play")) + "  ·  " + Hotkeys.labels.play_pause

    background: Rectangle {
        radius: Theme.radiusSm
        color: root.pressed ? Qt.darker(Theme.handle, 1.25)
             : root.hovered ? Qt.lighter(Theme.handle, 1.15) : Theme.handle
    }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: root.playing ? "pause" : "play"
            size: 14
            color: Theme.video
        }
    }
}
