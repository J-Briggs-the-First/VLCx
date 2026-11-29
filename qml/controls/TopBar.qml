import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Top row: menu, "folder › title" (later: click to open the library, brief §6), fullscreen.
// It auto-hides with the bottom bar and stays reachable in fullscreen (brief §2).
Rectangle {
    id: root

    required property VlcPlayer player
    property bool fullscreen: false
    readonly property bool hovered: hover.hovered
    signal toggleFullscreen()
    signal menuClicked()
    signal libraryClicked()
    signal titleClicked()
    property bool libraryOpen: false
    property bool folderActive: false

    implicitHeight: Theme.barHeight - 4
    color: Theme.surface

    HoverHandler { id: hover }
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        spacing: 6

        // App mark: an accent tile with the name. Not the VideoLAN cone (guardrails/07).
        Rectangle {
            width: 18; height: 18
            radius: Theme.radiusSm
            color: Theme.accent
            Label {
                anchors.centerIn: parent
                text: "x"
                color: Theme.video
                font.pixelSize: 12
                font.bold: true
            }
        }

        IconButton {
            iconName: "more"
            tip: qsTr("Menu")
            onClicked: root.menuClicked()
        }
        IconButton {
            iconName: "library"
            tip: (root.libraryOpen ? qsTr("Back to the player") : qsTr("Library")) + "  ·  Ctrl+L"
            active: root.libraryOpen
            onClicked: root.libraryClicked()
        }

        Item { Layout.fillWidth: true }

        // The show/folder name opens the compact library beside the video (brief §6).
        AbstractButton {
            id: titleButton
            Layout.maximumWidth: root.width * 0.6
            enabled: root.player.hasMedia
            hoverEnabled: true
            focusPolicy: Qt.NoFocus
            onClicked: root.titleClicked()
            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: qsTr("Show this folder")
            contentItem: Label {
                elide: Text.ElideMiddle
                textFormat: Text.PlainText
                color: root.folderActive ? Theme.accent : (titleButton.hovered ? Theme.textStrong : Theme.text)
                font.pixelSize: Theme.fontBody
                font.underline: titleButton.hovered
                text: !root.player.hasMedia ? "VLCx"
                    : (root.player.folderName ? root.player.folderName + "  ›  " : "") + root.player.title
            }
            background: Item {}
        }

        Item { Layout.fillWidth: true }

        IconButton {
            iconName: root.fullscreen ? "fullscreenExit" : "fullscreen"
            tip: (root.fullscreen ? qsTr("Exit fullscreen") + "  ·  Esc" : qsTr("Fullscreen") + "  ·  F")
            onClicked: root.toggleFullscreen()
        }
    }
}
