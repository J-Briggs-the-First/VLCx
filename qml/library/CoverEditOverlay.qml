import QtQuick
import QtQuick.Controls
import VLCx

// Pointing at a playlist's cover dims it and shows a round ✎ button in the middle: "Change cover".
// Put it inside the cover (it fills it) and set `shown` from the cover's hover.
Item {
    id: root

    property bool shown: false
    property bool compact: false          // tiles: a smaller button, no caption
    property real radius: Theme.radiusSm
    signal clicked()

    anchors.fill: parent
    z: 3
    visible: opacity > 0
    opacity: shown || button.visualFocus ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: 120 } }

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: "#8C000000"
    }

    Column {
        anchors.centerIn: parent
        spacing: 8
        AbstractButton {
            id: button
            objectName: root.objectName ? root.objectName + "Button" : "changeCoverButton"
            anchors.horizontalCenter: parent.horizontalCenter
            implicitWidth: root.compact ? 48 : 60
            implicitHeight: implicitWidth
            hoverEnabled: true
            Accessible.name: qsTr("Change cover")
            ToolTip.visible: hovered && root.compact
            ToolTip.text: qsTr("Change cover")
            onClicked: root.clicked()
            background: Rectangle {
                radius: width / 2
                color: button.pressed ? Theme.accent : button.hovered ? Qt.lighter(Theme.accent, 1.15) : Qt.rgba(1, 1, 1, 0.92)
                border.width: button.visualFocus ? 2 : 0
                border.color: Theme.accent
                Behavior on color { ColorAnimation { duration: 100 } }
            }
            contentItem: Item {
                Icon {
                    anchors.centerIn: parent
                    name: "edit"
                    size: root.compact ? 22 : 26
                    color: button.hovered || button.pressed ? "#FFFFFF" : "#141414"
                }
            }
        }
        Label {
            visible: !root.compact
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Change cover")
            color: "#FFFFFF"
            font.pixelSize: Theme.fontBody
            font.weight: Font.Medium
        }
    }
}
