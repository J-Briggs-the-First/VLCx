import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Square ON/OFF toggle from "Settings - global.png": a knob square plus a label cell, no pill.
AbstractButton {
    id: root

    checkable: true
    focusPolicy: Qt.TabFocus
    implicitWidth: 64
    implicitHeight: 28
    Accessible.role: Accessible.CheckBox
    Accessible.checked: checked

    contentItem: Item {}

    background: Rectangle {
        radius: Theme.radiusSm
        color: Theme.video
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.accent

        RowLayout {
            anchors.fill: parent
            anchors.margins: 3
            spacing: 2
            layoutDirection: root.checked ? Qt.RightToLeft : Qt.LeftToRight

            Rectangle {   // knob
                Layout.preferredWidth: 22
                Layout.fillHeight: true
                radius: 2
                color: root.checked ? Theme.accent : Theme.track
            }
            Rectangle {   // label cell
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 2
                color: root.checked ? Theme.accentSoft : "transparent"
                Label {
                    anchors.centerIn: parent
                    text: root.checked ? qsTr("ON") : qsTr("OFF")
                    color: root.checked ? Theme.accent : Theme.textMuted
                    font.pixelSize: Theme.fontCaption
                }
            }
        }
    }
}
