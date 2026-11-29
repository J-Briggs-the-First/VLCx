import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Big header for an album, an artist or Liked songs (phase 8, streaming-app style): the cover, what it
// is, the details the files tell us (artist, years, genres, songs, total time), Play and Shuffle.
Rectangle {
    id: root

    required property Library library
    required property var app
    required property string location
    required property var items

    readonly property var songs: items.filter(i => i.type === "media")
    readonly property var albums: items.filter(i => i.type === "album")
    readonly property string kind: location.startsWith("music:album:") ? "album" : location.startsWith("music:artist:") ? "artist" : "liked"
    readonly property var cover: songs.find(s => s.thumb) || songs[0] || null
    readonly property real totalMs: songs.reduce((sum, s) => sum + (s.durationMs || 0), 0)
    readonly property string title: kind === "album" ? (location.split("\t")[1] || qsTr("Unknown album"))
                                  : kind === "artist" ? (location.slice(13) || qsTr("Unknown artist")) : qsTr("Liked songs")

    function unique(list) { return list.filter((v, i) => v && list.indexOf(v) === i) }
    function totalText(ms) {
        const m = Math.round(ms / 60000)
        return m >= 60 ? qsTr("%1 h %2 min").arg(Math.floor(m / 60)).arg(m % 60) : qsTr("%1 min").arg(m)
    }
    readonly property string details: {
        const parts = []
        const years = unique(songs.map(s => String(s.year || "").slice(0, 4))).sort()
        if (kind === "album") {
            const artist = location.slice(12).split("\t")[0]
            if (artist) parts.push(artist)
            if (years.length) parts.push(years[years.length - 1])
        } else if (kind === "artist") {
            const albumCount = Math.max(albums.length, unique(songs.map(s => s.album)).length)
            parts.push(qsTr("%n album(s)", "", albumCount))
            const genres = unique(songs.map(s => s.genre))
            if (genres.length) parts.push(genres.slice(0, 3).join(", "))
            if (years.length) parts.push(years.length > 1 ? years[0] + "–" + years[years.length - 1] : years[0])
        }
        parts.push(qsTr("%n song(s)", "", songs.length))
        if (totalMs > 0) parts.push(totalText(totalMs))
        return parts.join("  ·  ")
    }

    implicitHeight: visible ? 196 : 0
    color: "transparent"

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 20
        anchors.rightMargin: 20
        anchors.topMargin: 16
        anchors.bottomMargin: 8
        spacing: 20

        Rectangle {   // cover (or a heart / note on a tile)
            Layout.preferredWidth: 164
            Layout.preferredHeight: 164
            radius: Theme.radiusMd
            color: root.kind === "liked" ? Theme.accentSoft : Theme.raised
            clip: true
            Repeater {   // recreated when the cover changes (Thumb picks its picture once)
                model: root.kind !== "liked" && root.cover ? [root.cover] : []
                delegate: Thumb {
                    required property var modelData
                    anchors.fill: parent
                    item: modelData
                    library: root.library
                    showProgress: false
                    showDuration: false
                }
            }
            Icon {
                anchors.centerIn: parent
                visible: root.kind === "liked"
                name: "heartFilled"
                size: 72
                color: Theme.accent
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignBottom
            spacing: 6
            Label {
                text: root.kind === "album" ? qsTr("ALBUM") : root.kind === "artist" ? qsTr("ARTIST") : qsTr("PLAYLIST")
                color: Theme.textMuted
                font.pixelSize: Theme.fontCaption
                font.letterSpacing: 1
            }
            Label {
                Layout.fillWidth: true
                text: root.title
                elide: Text.ElideRight
                color: Theme.textStrong
                font.pixelSize: 30
                font.weight: Font.DemiBold
            }
            Label {
                Layout.fillWidth: true
                text: root.details
                elide: Text.ElideRight
                color: Theme.text
                font.pixelSize: Theme.fontBody
            }
            RowLayout {
                Layout.topMargin: 8
                spacing: 8
                VButton {
                    objectName: "musicPlayButton"
                    primary: true
                    text: qsTr("Play")
                    enabled: root.songs.length > 0
                    onClicked: { root.app.player.shuffle = false; root.app.playItems(root.songs, 0) }
                }
                VButton {
                    text: qsTr("Shuffle")
                    enabled: root.songs.length > 1
                    onClicked: {
                        root.app.player.shuffle = true
                        root.app.playItems(root.songs, Math.floor(Math.random() * root.songs.length))
                    }
                }
            }
        }
    }
}
