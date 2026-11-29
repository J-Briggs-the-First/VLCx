import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Audio has no picture, so the stage shows what is playing (brief §6: music "looks completely
// different from a video, with a massive cover art"). Radio streams show their current song.
Item {
    id: root

    required property VlcPlayer player
    readonly property var meta: player.metadata
    readonly property string art: meta.artworkUrl ? meta.artworkUrl.toString() : ""

    RowLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 96, 900)
        spacing: 40

        Rectangle {
            id: cover
            readonly property real side: Math.min(root.height * 0.55, root.width * 0.38, 420)
            Layout.preferredWidth: side
            Layout.preferredHeight: side
            radius: Theme.radiusLg
            color: Theme.surface
            clip: true
            Image {
                anchors.fill: parent
                visible: root.art.length > 0
                source: root.art
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                sourceSize.width: 840
            }
            Icon {
                anchors.centerIn: parent
                visible: root.art.length === 0
                name: "music"
                size: cover.side * 0.36
                color: Theme.track
                accentColor: Theme.track
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8
            Label {
                Layout.fillWidth: true
                text: root.meta.title || root.player.title
                wrapMode: Text.WordWrap
                maximumLineCount: 3
                elide: Text.ElideRight
                color: Theme.textStrong
                font.pixelSize: 30
                font.weight: Font.Medium
            }
            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                text: [root.meta.artist, root.meta.album].filter(s => s).join("  —  ")
                elide: Text.ElideRight
                color: Theme.text
                font.pixelSize: Theme.fontHeader + 2
            }
            Label {
                Layout.fillWidth: true
                visible: !!root.meta.nowPlaying
                text: "♪  " + (root.meta.nowPlaying || "")
                elide: Text.ElideRight
                color: Theme.accent
                font.pixelSize: Theme.fontHeader
            }
            Label {
                visible: text.length > 0
                text: [root.meta.genre, root.meta.year].filter(s => s).join("  ·  ")
                color: Theme.textMuted
                font.pixelSize: Theme.fontBody
            }
        }
    }
}
