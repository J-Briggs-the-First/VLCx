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

    // A slim line above the bar, part of it: small cover, then title, artist and album, spaced to its right.
    implicitHeight: 40
    color: Theme.surface
    Rectangle {   // a hairline that fades out at both ends, rather than a hard edge
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 1
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 0.15; color: Theme.border }
            GradientStop { position: 0.85; color: Theme.border }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }

    MouseArea {   // the strip itself opens the full view
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: root.expandRequested()
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14      // in line with the bar's first button
        anchors.rightMargin: 10
        spacing: 0
        Rectangle {
            Layout.preferredWidth: 24
            Layout.preferredHeight: 24
            radius: 3
            color: Theme.raised
            clip: true
            Image { anchors.fill: parent; visible: root.art !== ""; source: root.art; fillMode: Image.PreserveAspectCrop; asynchronous: true; sourceSize: Qt.size(48, 48) }
            Icon { anchors.centerIn: parent; visible: root.art === ""; name: "music"; size: 14; color: Theme.textMuted }
        }
        Label {
            id: titleLabel
            objectName: "stripTitle"
            Layout.leftMargin: 12
            Layout.maximumWidth: Math.max(120, root.width * 0.4)
            text: root.meta.title || root.player.title
            elide: Text.ElideRight
            color: Theme.textStrong
            font.pixelSize: Theme.fontBody
            font.weight: Font.Medium
        }
        Label {
            id: whoLabel
            Layout.fillWidth: true
            Layout.leftMargin: 10
            readonly property string who: [root.meta.artist, root.meta.album].filter(s => s).join("  ·  ")
            text: who
            visible: who !== ""
            elide: Text.ElideRight
            color: Theme.textMuted
            font.pixelSize: Theme.fontCaption
        }
        Item { Layout.fillWidth: true; visible: !whoLabel.visible }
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
