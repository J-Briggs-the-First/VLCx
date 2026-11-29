import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Music keeps you where you are (phase 8 follow-up): playing a song from the library doesn't take over
// the window. This strip above the control bar shows what's playing (cover, title, artist · album, ♥)
// and opens the full now-playing view on request; Esc there comes back to the library.
Rectangle {
    id: root

    required property VlcPlayer player
    required property Library library
    signal expandRequested()

    readonly property var meta: player.metadata
    property string fallbackArt: ""
    readonly property string art: meta.artworkUrl ? meta.artworkUrl.toString() : fallbackArt
    readonly property string path: player.currentUrl.toString().startsWith("file:") ? AppUtils.localPath(player.currentUrl) : ""
    readonly property bool liked: library.musicRevision >= 0 && path !== "" && library.isLiked(path)

    implicitHeight: 60
    color: Theme.surface
    Rectangle { anchors { left: parent.left; right: parent.right; top: parent.top } height: 1; color: Theme.border }

    MouseArea {   // the strip itself opens the full view
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: root.expandRequested()
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 12
        Rectangle {
            Layout.preferredWidth: 44
            Layout.preferredHeight: 44
            radius: Theme.radiusSm
            color: Theme.raised
            clip: true
            Image { anchors.fill: parent; visible: root.art !== ""; source: root.art; fillMode: Image.PreserveAspectCrop; asynchronous: true; sourceSize: Qt.size(88, 88) }
            Icon { anchors.centerIn: parent; visible: root.art === ""; name: "music"; size: 22; color: Theme.textMuted }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Label {
                Layout.fillWidth: true
                text: root.meta.title || root.player.title
                elide: Text.ElideRight
                color: Theme.textStrong
                font.pixelSize: Theme.fontBody
                font.weight: Font.Medium
            }
            Label {
                Layout.fillWidth: true
                text: [root.meta.artist, root.meta.album].filter(s => s).join("  ·  ")
                elide: Text.ElideRight
                color: Theme.textMuted
                font.pixelSize: Theme.fontCaption
            }
        }
        IconButton {
            visible: root.path !== ""
            iconName: root.liked ? "heartFilled" : "heart"
            active: root.liked
            tip: root.liked ? qsTr("Remove from Liked songs") : qsTr("Add to Liked songs")
            onClicked: root.library.setLiked(root.path, !root.liked)
        }
        IconButton {
            objectName: "expandNowPlaying"
            iconName: "fullscreen"
            tip: qsTr("Now playing")
            onClicked: root.expandRequested()
        }
    }
}
