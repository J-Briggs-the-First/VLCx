import QtQuick
import QtQuick.Controls
import VLCx

// Input well from the Figma settings frames: darkest background, no border until focused.
TextField {
    id: root

    implicitHeight: 34
    leftPadding: 12
    rightPadding: 12
    color: Theme.textStrong
    placeholderTextColor: Theme.textMuted
    selectionColor: Theme.accent
    selectedTextColor: Theme.video
    font.pixelSize: Theme.fontBody
    selectByMouse: true

    background: Rectangle {
        implicitWidth: 240
        radius: Theme.radiusSm
        color: Theme.video
        border.width: root.activeFocus ? 1 : 0
        border.color: Theme.accent
    }
}
