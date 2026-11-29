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
            tip: qsTr("Menu (coming soon)")
            onClicked: root.menuClicked()
        }

        Item { Layout.fillWidth: true }

        Label {
            Layout.maximumWidth: root.width * 0.6
            elide: Text.ElideMiddle
            textFormat: Text.PlainText
            color: Theme.text
            font.pixelSize: Theme.fontBody
            text: !root.player.hasMedia ? "VLCx"
                : (root.player.folderName ? root.player.folderName + "  ›  " : "") + root.player.title
        }

        Item { Layout.fillWidth: true }

        IconButton {
            iconName: root.fullscreen ? "fullscreenExit" : "fullscreen"
            tip: (root.fullscreen ? qsTr("Exit fullscreen") + "  ·  Esc" : qsTr("Fullscreen") + "  ·  F")
            onClicked: root.toggleFullscreen()
        }
    }
}
