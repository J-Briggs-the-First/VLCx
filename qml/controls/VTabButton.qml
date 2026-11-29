import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Tab from "Subtitles.png": icon + label, accent underline when current. Used by the track popup
// and the media sidebar.
AbstractButton {
    id: root

    required property string iconName
    required property string label
    property bool current: false
    property bool compact: false     // icon only, label in the tooltip

    Layout.fillWidth: true
    implicitHeight: 40
    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    Accessible.role: Accessible.PageTab
    Accessible.name: label
    ToolTip.visible: compact && hovered
    ToolTip.text: label

    contentItem: Item {
        Row {
            anchors.centerIn: parent
            spacing: 6
            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: root.iconName
                size: 16
                color: root.current ? Theme.accent : (root.hovered ? Theme.textStrong : Theme.text)
            }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                visible: !root.compact
                text: root.label
                color: root.current ? Theme.textStrong : Theme.text
                font.pixelSize: Theme.fontBody
            }
        }
        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 8; rightMargin: 8 }
            height: 2
            radius: 1
            color: Theme.accent
            visible: root.current
        }
    }
}
