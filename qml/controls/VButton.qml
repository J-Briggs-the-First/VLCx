import QtQuick
import QtQuick.Controls
import VLCx

// Rectangular button ("Browse" in "Settings - global.png"). `primary` uses the selected-segment look:
// soft accent background with accent text.
Button {
    id: root

    property bool primary: false

    focusPolicy: Qt.TabFocus
    hoverEnabled: true
    leftPadding: 16
    rightPadding: 16
    implicitHeight: 34
    opacity: enabled ? 1.0 : 0.4

    contentItem: Label {
        text: root.text
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        color: root.primary ? Theme.accent : Theme.textStrong
        font.pixelSize: Theme.fontBody
        font.weight: Font.Medium
    }

    background: Rectangle {
        implicitWidth: 96
        radius: Theme.radiusSm
        color: root.primary
            ? (root.pressed ? Qt.darker(Theme.accentSoft, 1.2) : (root.hovered ? Qt.lighter(Theme.accentSoft, 1.3) : Theme.accentSoft))
            : (root.pressed ? Theme.track : (root.hovered ? Qt.lighter(Theme.raised, 1.2) : Theme.raised))
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.accent
    }
}
