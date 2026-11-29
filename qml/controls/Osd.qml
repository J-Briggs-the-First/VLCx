import QtQuick
import QtQuick.Controls
import VLCx

// On-screen message that names the action and the key that triggered it (brief §8),
// e.g. "Volume 80 %  ·  Ctrl+↑".
Rectangle {
    id: root

    function show(message, shortcut) {
        label.text = shortcut ? message + "   ·   " + shortcut : message
        opacity = 1
        hideTimer.restart()
    }

    width: label.implicitWidth + 28
    height: 32
    radius: Theme.radiusMd
    color: Theme.surface
    border.color: Theme.border
    opacity: 0
    visible: opacity > 0

    Behavior on opacity { NumberAnimation { duration: root.opacity > 0 ? Theme.fadeOut : Theme.fadeIn } }

    Label {
        id: label
        anchors.centerIn: parent
        color: Theme.textStrong
        font.pixelSize: Theme.fontBody
    }

    Timer {
        id: hideTimer
        interval: 1200
        onTriggered: root.opacity = 0
    }
}
