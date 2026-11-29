import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// "Label ............ [control]" row, the basic settings line from the Figma settings frames.
// An optional ⓘ shows a description on hover (brief §9: every setting explains itself).
RowLayout {
    id: root

    property string label: ""
    property string info: ""
    default property alias control: slot.data

    Layout.fillWidth: true
    spacing: 8

    Label {
        text: root.label
        color: Theme.text
        font.pixelSize: Theme.fontBody
        elide: Text.ElideRight
        Layout.fillWidth: !infoIcon.visible
    }
    Icon {
        id: infoIcon
        visible: root.info.length > 0
        name: "info"
        size: 14
        color: Theme.textMuted
        HoverHandler { id: infoHover }
        ToolTip.visible: infoHover.hovered
        ToolTip.text: root.info
        ToolTip.delay: 300
    }
    Item { Layout.fillWidth: infoIcon.visible }
    Item {
        id: slot
        implicitWidth: childrenRect.width
        implicitHeight: childrenRect.height
    }
}
