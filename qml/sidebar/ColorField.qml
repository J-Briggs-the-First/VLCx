import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// "#B8B8B8 [■]" from "Subtitles.png": a hex field with a swatch; clicking the swatch offers common
// subtitle colours.
RowLayout {
    id: root

    property string value: "#FFFFFF"
    property var swatches: ["#FFFFFF", "#F4F4F4", "#B8B8B8", "#FFFF00", "#FFD966", "#00FFFF", "#7CFC00", "#000000"]
    signal picked(string color)

    spacing: 6

    VTextField {
        implicitWidth: 104
        implicitHeight: 30
        text: activeFocus ? text : root.value.toUpperCase()
        validator: RegularExpressionValidator { regularExpression: /#?[0-9A-Fa-f]{0,6}/ }
        onAccepted: {
            const t = text.startsWith("#") ? text : "#" + text
            if (/^#[0-9A-Fa-f]{6}$/.test(t)) root.picked(t.toUpperCase())
            focus = false
        }
    }
    AbstractButton {
        implicitWidth: 30
        implicitHeight: 30
        focusPolicy: Qt.TabFocus
        Accessible.name: qsTr("Choose colour")
        onClicked: palette.open()
        background: Rectangle {
            radius: Theme.radiusSm
            color: Theme.video
            Rectangle {
                anchors.fill: parent
                anchors.margins: 5
                radius: 2
                color: root.value
                border.color: Theme.track
            }
        }
        Popup {
            id: palette
            y: parent.height + 4
            x: parent.width - width
            padding: 6
            background: Rectangle { color: Theme.surface; radius: Theme.radiusMd; border.color: Theme.border }
            contentItem: Row {
                spacing: 4
                Repeater {
                    model: root.swatches
                    delegate: Rectangle {
                        required property string modelData
                        width: 24; height: 24
                        radius: 3
                        color: modelData
                        border.width: modelData.toUpperCase() === root.value.toUpperCase() ? 2 : 1
                        border.color: modelData.toUpperCase() === root.value.toUpperCase() ? Theme.accent : Theme.track
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: { root.picked(parent.modelData); palette.close() }
                        }
                    }
                }
            }
        }
    }
}
