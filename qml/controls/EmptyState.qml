import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Shown before anything is opened. The library Home page will replace this (brief §6).
ColumnLayout {
    id: root

    property string errorText: ""
    signal openRequested()

    spacing: 14

    Icon {
        Layout.alignment: Qt.AlignHCenter
        name: "open"
        size: 40
        color: Theme.textMuted
    }

    Label {
        Layout.alignment: Qt.AlignHCenter
        text: qsTr("Drop media here, or open a file")
        color: Theme.text
        font.pixelSize: Theme.fontHeader
    }

    Button {
        id: openButton
        Layout.alignment: Qt.AlignHCenter
        focusPolicy: Qt.NoFocus
        text: qsTr("Open file…") + "   Ctrl+O"
        onClicked: root.openRequested()
        contentItem: Label {
            text: openButton.text
            color: Theme.textStrong
            font.pixelSize: Theme.fontBody
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            implicitWidth: 160
            implicitHeight: 34
            radius: Theme.radiusSm
            color: openButton.pressed ? Theme.track : (openButton.hovered ? Theme.raised : Theme.surface)
            border.color: Theme.border
        }
    }

    Label {
        Layout.alignment: Qt.AlignHCenter
        visible: root.errorText.length > 0
        text: root.errorText
        color: Theme.accent
        font.pixelSize: Theme.fontBody
    }
}
