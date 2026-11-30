import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Music → Playlists (phase 8): your own playlists and the ones imported from Spotify, as cover tiles.
// A Spotify playlist shows how much of it is on this computer; what's missing is counted in red.
Flickable {
    id: root

    required property Library library
    required property var app
    signal open(string location)

    readonly property var spotify: library.musicRevision >= 0 ? library.spotifyPlaylists() : []
    readonly property var own: library.musicRevision >= 0 && library.revision >= 0 ? library.playlists() : []

    // The tile menu: rename, cover, order (and remove, for imports).
    property var menuTarget: ({})       // { kind: "spotify" | "own", id, name, count, customCover }
    function showMenu(target, item) {
        menuTarget = target
        tileMenu.popup(item, item.width / 2, item.height / 2)
    }
    function move(delta) {
        const list = menuTarget.kind === "spotify" ? spotify : own
        const at = list.findIndex(p => p.id === menuTarget.id)
        const to = delta === "start" ? 0 : at + delta
        if (menuTarget.kind === "spotify") library.moveSpotifyPlaylist(menuTarget.id, to)
        else library.movePlaylist(menuTarget.id, to)
    }
    VMenu {
        id: tileMenu
        VMenuItem { text: qsTr("Open"); iconName: "music"; onTriggered: root.open(root.menuTarget.kind === "spotify" ? "music:spotify:" + root.menuTarget.id : "playlist:" + root.menuTarget.id) }
        VMenuSeparator {}
        VMenuItem { objectName: "renamePlaylist"; text: qsTr("Rename…"); iconName: "edit"; onTriggered: root.app.renamePlaylistTile(root.menuTarget) }
        VMenuItem { text: qsTr("Change cover…"); iconName: "snapshot"; onTriggered: root.app.choosePlaylistCover(root.menuTarget) }
        VMenuItem {
            visible: root.menuTarget.customCover === true
            text: root.menuTarget.kind === "spotify" ? qsTr("Use Spotify's cover") : qsTr("Remove the cover")
            // (the VLCx cover only; Spotify's own cover is never changed)
            iconName: "close"
            onTriggered: root.menuTarget.kind === "spotify" ? root.library.setSpotifyPlaylistCover(root.menuTarget.id, "")
                                                            : root.library.setPlaylistCover(root.menuTarget.id, "")
        }
        VMenuSeparator {}
        VMenuItem { text: qsTr("Move earlier"); iconName: "back"; onTriggered: root.move(-1) }
        VMenuItem { text: qsTr("Move later"); iconName: "forward"; onTriggered: root.move(1) }
        VMenuItem { text: qsTr("Move to the start"); onTriggered: root.move("start") }
        VMenuSeparator { visible: root.menuTarget.kind === "spotify" }
        VMenuItem {
            visible: root.menuTarget.kind === "spotify"
            text: qsTr("Remove this import"); iconName: "close"
            onTriggered: root.library.removeSpotifyPlaylist(root.menuTarget.id)
        }
    }

    contentHeight: column.implicitHeight + 40
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    ColumnLayout {
        id: column
        x: 20
        y: 12
        width: root.width - 40
        spacing: 12

        // ---- From Spotify
        RowLayout {
            Layout.fillWidth: true
            Label { text: qsTr("From Spotify"); color: Theme.textStrong; font.pixelSize: 21; font.weight: Font.DemiBold }
            Label {
                visible: root.app.spotify.state === "connected"
                text: qsTr("· %1").arg(root.app.spotify.userName)
                color: Theme.textMuted
                font.pixelSize: Theme.fontBody
            }
            Item { Layout.fillWidth: true }
            VButton {
                objectName: "importSpotifyButton"
                primary: root.spotify.length === 0
                text: root.spotify.length === 0 ? qsTr("Import from Spotify…") : qsTr("Import more or sync…")
                onClicked: root.app.openSpotify()
            }
        }

        ProgressLine {
            Layout.fillWidth: true
            visible: root.library.matching || root.app.spotify.busy
            text: root.library.matching ? qsTr("Matching with your music… %1 %").arg(Math.round(root.library.matchProgress * 100))
                                        : (root.app.spotify.status || qsTr("Reading from Spotify…"))
            value: root.library.matching ? root.library.matchProgress : root.app.spotify.progress
        }

        // Invitation when nothing is imported yet
        Rectangle {
            Layout.fillWidth: true
            visible: root.spotify.length === 0
            implicitHeight: invite.implicitHeight + 32
            radius: Theme.radiusMd
            color: Theme.surface
            border.color: Theme.border
            ColumnLayout {
                id: invite
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 16 }
                spacing: 6
                Label {
                    text: qsTr("Bring your Spotify playlists to your own music")
                    color: Theme.textStrong
                    font.pixelSize: Theme.fontBody + 2
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("VLCx reads your Liked Songs and playlists (read only) and rebuilds them from the music files on this computer. Songs you don't have are shown in red, with ways to play or get them.")
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontBody
                }
            }
        }

        Flow {
            Layout.fillWidth: true
            spacing: 14
            visible: root.spotify.length > 0
            Repeater {
                model: root.spotify
                delegate: PlaylistTile {
                    id: sTile
                    required property var modelData
                    objectName: "spotifyTile"
                    title: modelData.name
                    image: root.app.spotify.imageSource(modelData.image)
                    liked: modelData.id === "liked"
                    line: qsTr("%1 of %2 on this computer").arg(modelData.found + modelData.check).arg(modelData.count)
                    missing: modelData.missing
                    onClicked: root.open(modelData.location)
                    onMenuRequested: root.showMenu({ kind: "spotify", id: modelData.id, name: modelData.name,
                                                     spotifyName: modelData.spotifyName, customCover: modelData.customCover }, sTile)
                    onCoverRequested: root.app.choosePlaylistCover({ kind: "spotify", id: modelData.id, name: modelData.name })
                }
            }
        }

        // ---- Your playlists
        Label {
            Layout.topMargin: 16
            text: qsTr("Your playlists")
            color: Theme.textStrong
            font.pixelSize: 21
            font.weight: Font.DemiBold
        }
        Label {
            visible: root.own.length === 0
            text: qsTr("None yet. Save the queue as a playlist, or use “Add to playlist” on any song.")
            color: Theme.textMuted
            font.pixelSize: Theme.fontBody
        }
        Flow {
            Layout.fillWidth: true
            spacing: 14
            Repeater {
                model: root.own
                delegate: PlaylistTile {
                    id: oTile
                    required property var modelData
                    title: modelData.name
                    image: modelData.image || ""
                    line: qsTr("%n item(s)", "", modelData.count)
                    onClicked: root.open("playlist:" + modelData.id)
                    onMenuRequested: root.showMenu({ kind: "own", id: modelData.id, name: modelData.name, customCover: (modelData.image || "") !== "" }, oTile)
                    onCoverRequested: root.app.choosePlaylistCover({ kind: "own", id: modelData.id, name: modelData.name })
                }
            }
        }
    }

    component PlaylistTile: AbstractButton {
        id: tile
        signal menuRequested()
        signal coverRequested()
        property string title
        property string image
        property string line
        property int missing: 0
        property bool liked: false
        width: 176
        height: 236
        hoverEnabled: true
        Accessible.name: title
        background: Rectangle {
            radius: Theme.radiusMd
            color: tile.hovered ? Theme.raised : "transparent"
        }
        TapHandler { acceptedButtons: Qt.RightButton; onTapped: tile.menuRequested() }
        IconButton {   // ⋯ on hover: rename, cover, order
            objectName: "tileMenuButton"
            z: 2
            anchors { right: parent.right; top: parent.top; margins: 12 }
            visible: tile.hovered
            iconName: "more"
            tip: qsTr("Rename, cover, order…")
            onClicked: tile.menuRequested()
        }
        contentItem: ColumnLayout {
            spacing: 4
            Rectangle {
                Layout.preferredWidth: 160
                Layout.preferredHeight: 160
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 2
                radius: Theme.radiusSm
                color: tile.liked ? Theme.accentSoft : Theme.raised
                clip: true
                Image {
                    anchors.fill: parent
                    visible: tile.image !== "" && status === Image.Ready
                    source: tile.image
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    sourceSize: Qt.size(320, 320)
                }
                Icon {
                    anchors.centerIn: parent
                    visible: tile.image === ""
                    name: tile.liked ? "heartFilled" : "music"
                    size: 56
                    color: tile.liked ? Theme.accent : Theme.textMuted
                }
                IconButton {   // ✎ on hover: the cover dialog
                    objectName: "tileEditCover"
                    anchors { right: parent.right; bottom: parent.bottom; margins: 6 }
                    visible: tile.hovered
                    iconName: "edit"
                    tip: qsTr("Edit cover")
                    onClicked: tile.coverRequested()
                    background: Rectangle { radius: Theme.radiusSm; color: "#CC000000" }
                }
            }
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 8
                Layout.rightMargin: 8
                text: tile.title
                elide: Text.ElideRight
                color: Theme.textStrong
                font.pixelSize: Theme.fontBody
            }
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 8
                Layout.rightMargin: 8
                text: tile.line
                elide: Text.ElideRight
                color: Theme.textMuted
                font.pixelSize: Theme.fontCaption
            }
            Label {
                Layout.leftMargin: 8
                visible: tile.missing > 0
                text: qsTr("%n missing", "", tile.missing)
                color: Theme.danger
                font.pixelSize: Theme.fontCaption
            }
            Item { Layout.fillHeight: true }
        }
    }
}
