import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// A Spotify playlist rebuilt from your files (phase 8). Spotify's order is kept. Each track is:
//   found / linked: plays from your file (♥ to like it);
//   check:          a likely file; confirm (✓) or reject (✕);
//   missing:        in red, with Play in Spotify, Play in YouTube Music, Choose the file…, Find it in a store.
// Play / Shuffle queue the tracks you have, in order.
Item {
    id: root

    required property Library library
    required property var app
    required property string playlistId

    // musicRevision (likes, imports, matching), not revision: playing a song touches the history,
    // and must not re-read a 1,500-song playlist each time.
    readonly property var info: library.musicRevision >= 0 ? library.spotifyPlaylist(playlistId) : ({})
    readonly property var tracks: library.musicRevision >= 0 ? library.spotifyTracks(playlistId) : []
    readonly property var playable: tracks.filter(t => t.state !== "missing" && t.path !== "")
    property string onlyState: ""      // "" = all; "missing" = just the gaps

    function playFrom(track) {
        const urls = playable.map(t => t.url)
        const start = Math.max(0, playable.findIndex(t => t.pos === track.pos))
        if (urls.length === 0) return
        root.app.keepLibraryOnce = true          // stays in the library: the now-playing strip shows it
        root.app.player.playList(urls, start)
        root.app.player.setQueueAlbums(playable.map(t => t.album || ""))
    }
    function durationText(ms) {
        const s = Math.round(ms / 1000)
        return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0")
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // ---- Header
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            Layout.topMargin: 16
            Layout.bottomMargin: 12
            spacing: 20
            Rectangle {
                Layout.preferredWidth: 150
                Layout.preferredHeight: 150
                radius: Theme.radiusMd
                color: root.playlistId === "liked" ? Theme.accentSoft : Theme.raised
                clip: true
                Image {
                    anchors.fill: parent
                    visible: status === Image.Ready
                    source: root.app.spotify.imageSource(root.info.image || "")
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    sourceSize: Qt.size(300, 300)
                }
                Icon {
                    anchors.centerIn: parent
                    visible: !root.info.image
                    name: root.playlistId === "liked" ? "heartFilled" : "music"
                    size: 64
                    color: root.playlistId === "liked" ? Theme.accent : Theme.textMuted
                }
                // ✎ on hover: change the VLCx cover (Spotify's stays as it is).
                HoverHandler { id: coverHover }
                Rectangle {
                    anchors.fill: parent
                    visible: coverHover.hovered
                    color: "#88000000"
                }
                VButton {
                    objectName: "editCoverButton"
                    anchors.centerIn: parent
                    visible: coverHover.hovered
                    text: qsTr("✎  Edit cover")
                    onClicked: root.app.choosePlaylistCover({ kind: "spotify", id: root.playlistId, name: root.info.name })
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignBottom
                spacing: 6
                Label { text: qsTr("PLAYLIST · FROM SPOTIFY"); color: Theme.textMuted; font.pixelSize: Theme.fontCaption; font.letterSpacing: 1 }
                Label {
                    Layout.fillWidth: true
                    text: root.info.name || ""
                    elide: Text.ElideRight
                    color: Theme.textStrong
                    font.pixelSize: 30
                    font.weight: Font.DemiBold
                }
                RowLayout {
                    spacing: 14
                    Label {
                        text: qsTr("%1 of %2 on this computer").arg((root.info.found || 0) + (root.info.check || 0)).arg(root.info.count || 0)
                        color: Theme.text
                        font.pixelSize: Theme.fontBody
                    }
                    Label {
                        visible: (root.info.check || 0) > 0
                        text: qsTr("%n to check", "", root.info.check || 0)
                        color: Theme.warning
                        font.pixelSize: Theme.fontBody
                    }
                    AbstractButton {   // the red count filters to the gaps
                        visible: (root.info.missing || 0) > 0
                        objectName: "missingFilter"
                        hoverEnabled: true
                        onClicked: root.onlyState = root.onlyState === "missing" ? "" : "missing"
                        contentItem: Label {
                            text: (root.onlyState === "missing" ? "✓ " : "") + qsTr("%n missing", "", root.info.missing || 0)
                            color: Theme.danger
                            font.pixelSize: Theme.fontBody
                            font.underline: parent.hovered
                        }
                        background: Item {}
                    }
                }
                RowLayout {
                    Layout.topMargin: 6
                    spacing: 8
                    VButton {
                        objectName: "spotifyPlayButton"
                        primary: true
                        text: qsTr("Play")
                        enabled: root.playable.length > 0
                        onClicked: { root.app.player.shuffle = false; root.playFrom(root.playable[0]) }
                    }
                    VButton {
                        text: qsTr("Shuffle")
                        enabled: root.playable.length > 1
                        onClicked: { root.app.player.shuffle = true; root.playFrom(root.playable[Math.floor(Math.random() * root.playable.length)]) }
                    }
                    VButton {
                        text: qsTr("Match again")
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Look for these songs again, e.g. after adding a music folder. Your own choices are kept.")
                        enabled: !root.library.matching
                        onClicked: root.library.reconcileSpotify(root.playlistId)
                        Connections {
                            target: root.library
                            function onReconcileFinished(id, found) {
                                if (id === root.playlistId) root.app.act(qsTr("%n song(s) found on this computer", "", found), "")
                            }
                        }
                    }
                    IconButton {
                        iconName: "more"
                        tip: qsTr("More")
                        onClicked: pageMenu.popup()
                        VMenu {
                            id: pageMenu
                            VMenuItem { text: qsTr("Sync with Spotify…"); iconName: "sync"; onTriggered: root.app.openSpotify() }
                            VMenuItem { text: qsTr("Open in Spotify"); iconName: "external"; enabled: root.playlistId !== "liked"
                                        onTriggered: Qt.openUrlExternally("https://open.spotify.com/playlist/" + root.playlistId) }
                            VMenuSeparator {}
                            VMenuItem { text: qsTr("Remove this import"); iconName: "close"
                                        onTriggered: { root.library.removeSpotifyPlaylist(root.playlistId); root.app.openLibrary("music:playlists") } }
                        }
                    }
                }
            }
        }

        ProgressLine {
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            Layout.bottomMargin: 8
            visible: root.library.matching || root.app.spotify.busy
            text: root.library.matching ? qsTr("Matching with your music… %1 %").arg(Math.round(root.library.matchProgress * 100))
                                        : (root.app.spotify.status || qsTr("Reading from Spotify…"))
            value: root.library.matching ? root.library.matchProgress : root.app.spotify.progress
        }

        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.border }

        // ---- Tracks
        ListView {
            id: list
            objectName: "spotifyTrackList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: root.onlyState === "" ? root.tracks : root.tracks.filter(t => t.state === root.onlyState)
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                id: row
                required property var modelData
                required property int index
                readonly property bool missing: modelData.state === "missing"
                readonly property bool likely: modelData.state === "check"
                readonly property bool current: !missing && root.app.player.currentUrl.toString() === String(modelData.url)
                width: ListView.view.width - 12
                height: likely ? 60 : 48
                x: 6
                radius: Theme.radiusSm
                color: current ? Theme.accentSoft : rowArea.containsMouse ? Theme.raised : "transparent"
                MouseArea {
                    id: rowArea
                    anchors.fill: parent
                    hoverEnabled: true
                    onDoubleClicked: if (!row.missing) root.playFrom(row.modelData)
                }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 6
                    spacing: 12
                    Label {   // position, or ▶ on hover for playable tracks
                        Layout.preferredWidth: 26
                        horizontalAlignment: Text.AlignRight
                        text: rowArea.containsMouse && !row.missing ? "▶" : String(row.modelData.pos + 1)
                        color: row.missing ? Theme.danger : Theme.textMuted
                        font.pixelSize: Theme.fontBody
                        MouseArea { anchors.fill: parent; enabled: !row.missing; onClicked: root.playFrom(row.modelData) }
                    }
                    Rectangle {   // album art (Spotify's), dimmed when missing
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        radius: 3
                        color: Theme.raised
                        clip: true
                        opacity: row.missing ? 0.45 : 1
                        Image {   // Spotify's art, or your file's when Spotify gives none
                            anchors.fill: parent
                            source: row.modelData.image ? root.app.spotify.imageSource(row.modelData.image) : (row.modelData.thumb ? AppUtils.localFileUrl(row.modelData.thumb) : "")
                            asynchronous: true
                            sourceSize: Qt.size(72, 72)
                            fillMode: Image.PreserveAspectCrop
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Label {
                            Layout.fillWidth: true
                            text: row.modelData.title
                            elide: Text.ElideRight
                            color: row.missing ? Theme.danger : row.current ? Theme.accent : Theme.textStrong
                            font.pixelSize: Theme.fontBody
                        }
                        Label {
                            Layout.fillWidth: true
                            text: row.modelData.artist + (row.modelData.album ? "  ·  " + row.modelData.album : "")
                            elide: Text.ElideRight
                            color: row.missing ? Qt.darker(Theme.danger, 1.3) : Theme.textMuted
                            font.pixelSize: Theme.fontCaption
                        }
                        Label {   // which file a likely match is
                            Layout.fillWidth: true
                            visible: row.likely
                            text: qsTr("Likely: %1").arg(AppUtils.fileName(row.modelData.url))
                            elide: Text.ElideMiddle
                            color: Theme.warning
                            font.pixelSize: Theme.fontCaption
                        }
                    }

                    // Found: ♥ and the source
                    IconButton {
                        visible: !row.missing && !row.likely
                        iconName: row.modelData.liked ? "heartFilled" : "heart"
                        active: row.modelData.liked
                        opacity: rowArea.containsMouse || row.modelData.liked ? 1 : 0
                        tip: row.modelData.liked ? qsTr("Remove from Liked songs") : qsTr("Add to Liked songs")
                        onClicked: root.library.setLiked(row.modelData.path, !row.modelData.liked)
                    }
                    Label {
                        visible: row.modelData.state === "linked"
                        text: qsTr("your choice")
                        color: Theme.textMuted
                        font.pixelSize: Theme.fontCaption
                    }
                    // Likely: confirm or reject
                    VButton {
                        visible: row.likely
                        objectName: "confirmMatch"
                        text: qsTr("That's it")
                        implicitHeight: 28
                        leftPadding: 10; rightPadding: 10
                        onClicked: root.library.confirmSpotifyMatch(root.playlistId, row.modelData.pos)
                    }
                    IconButton {
                        visible: row.likely
                        iconName: "close"
                        tip: qsTr("Not this file")
                        onClicked: root.library.rejectSpotifyMatch(root.playlistId, row.modelData.pos)
                    }
                    // Missing: ways to play or get it
                    VButton {
                        visible: row.missing && row.modelData.id !== ""
                        objectName: "playInSpotify"
                        text: qsTr("Spotify")
                        implicitHeight: 28
                        leftPadding: 10; rightPadding: 10
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Play in Spotify (the app or the web player)")
                        onClicked: Qt.openUrlExternally(root.app.spotify.spotifyTrackUrl(row.modelData.id))
                    }
                    VButton {
                        visible: row.missing
                        objectName: "playInYouTubeMusic"
                        text: qsTr("YouTube Music")
                        implicitHeight: 28
                        leftPadding: 10; rightPadding: 10
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Search for it in YouTube Music")
                        onClicked: Qt.openUrlExternally(root.app.spotify.youTubeMusicSearchUrl(row.modelData.artist, row.modelData.title))
                    }
                    IconButton {
                        visible: row.missing
                        objectName: "chooseFile"
                        iconName: "link"
                        tip: qsTr("Choose the file… (if you have it under another name)")
                        onClicked: root.app.linkSpotifyFile(root.playlistId, row.modelData.pos, row.modelData.title)
                    }
                    IconButton {
                        visible: row.missing
                        iconName: "store"
                        tip: qsTr("Find it in a store")
                        onClicked: storeMenu.popup()
                        VMenu {
                            id: storeMenu
                            title: qsTr("Find it in a store")
                            Instantiator {
                                model: row.missing ? root.app.spotify.storeSearchUrls(row.modelData.artist, row.modelData.title) : []
                                delegate: VMenuItem {
                                    required property var modelData
                                    text: modelData.name
                                    iconName: "external"
                                    onTriggered: Qt.openUrlExternally(modelData.url)
                                }
                                onObjectAdded: (i, o) => storeMenu.insertItem(i, o)
                                onObjectRemoved: (i, o) => storeMenu.removeItem(o)
                            }
                        }
                    }
                    Label {
                        Layout.preferredWidth: 44
                        horizontalAlignment: Text.AlignRight
                        text: row.modelData.durationMs > 0 ? root.durationText(row.modelData.durationMs) : ""
                        color: Theme.textMuted
                        font.pixelSize: Theme.fontCaption
                    }
                }
            }
            Label {
                anchors.centerIn: parent
                visible: list.count === 0
                text: root.onlyState === "missing" ? qsTr("Nothing missing: every song is on this computer.") : qsTr("This playlist is empty.")
                color: Theme.textMuted
                font.pixelSize: Theme.fontBody
            }
        }
    }
}
