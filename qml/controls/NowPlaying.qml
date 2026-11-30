import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Audio has no picture, so the stage shows what is playing (brief §6: music "looks completely
// different from a video, with a massive cover art"). Radio streams show their current song.
Item {
    id: root

    required property VlcPlayer player
    signal backRequested()
    // The scene behind the cover (Settings → Interface → Now-playing scene): "aurora" | "world" | "none".
    property string scene: "aurora"
    property real level: 0               // the music's loudness now (Main: from the waveform)
    signal sceneCycled()
    readonly property bool world: scene === "world"
    readonly property var meta: player.metadata
    property string fallbackArt: ""      // e.g. Spotify's album picture for a file without its own
    readonly property string art: meta.artworkUrl ? meta.artworkUrl.toString() : fallbackArt

    // Northern lights hanging below the top bar, moving with the music.
    Aurora {
        id: aurora
        objectName: "aurora"
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: parent.height * 0.92      // tall curtains, from just below the top bar
        visible: root.scene === "aurora"
        running: root.visible && visible && root.player.playing
        level: root.level
    }
    // Another world, across the whole screen.
    OtherWorld {
        id: otherWorld
        objectName: "otherWorld"
        anchors.fill: parent
        visible: root.world
        running: root.visible && visible && root.player.playing
        level: root.level
    }

    // In the other world the cover steps aside: a smaller card in the lower left, so the scene fills the screen.
    RowLayout {
        id: card
        anchors.centerIn: root.world ? undefined : parent
        anchors.left: root.world ? parent.left : undefined
        anchors.bottom: root.world ? parent.bottom : undefined
        anchors.margins: root.world ? 32 : 0
        width: root.world ? Math.min(parent.width - 64, 560) : Math.min(parent.width - 96, 900)
        spacing: root.world ? 20 : 40

        Rectangle {
            id: cover
            readonly property real side: root.world ? Math.min(root.height * 0.22, 160) : Math.min(root.height * 0.55, root.width * 0.38, 420)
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

    VButton {   // the scene: aurora → another world → just the cover
        objectName: "sceneButton"
        anchors { right: parent.right; top: parent.top; margins: 16 }
        text: "✦  " + ({ aurora: qsTr("Aurora"), world: qsTr("Another world"), none: qsTr("Cover only") })[root.scene]
        ToolTip.visible: hovered
        ToolTip.text: qsTr("Change the scene (Settings → Interface → Now-playing scene)")
        onClicked: root.sceneCycled()
    }

    // The way back (Esc does the same).
    VButton {
        objectName: "backToLibrary"
        anchors { left: parent.left; top: parent.top; margins: 16 }
        text: qsTr("‹  Back to library") + "   Esc"
        onClicked: root.backRequested()
    }
}
