import QtQuick
import QtQuick.Controls
import VLCx

// Icon-only button. Never takes keyboard focus, so Space always reaches the play/pause shortcut.
// Every icon button needs an accessible name and a tooltip (guardrails/07-legal-privacy-a11y.md).
AbstractButton {
    id: root

    required property string iconName
    property string tip: ""
    property bool active: false

    implicitWidth: Theme.hitSize
    implicitHeight: Theme.hitSize
    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    opacity: enabled ? 1.0 : 0.35

    Accessible.name: tip
    ToolTip.visible: hovered && tip.length > 0
    ToolTip.delay: 600
    ToolTip.text: tip

    background: Rectangle {
        radius: Theme.radiusSm
        color: root.pressed ? Theme.track : (root.hovered ? Theme.raised : "transparent")
    }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: root.iconName
            color: root.active ? Theme.accent : (root.hovered ? Theme.textStrong : Theme.text)
        }
    }
}
