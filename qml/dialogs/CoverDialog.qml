import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Playlist cover (✎ on a cover, or the tile's ⋯ → Change cover…).
// An imported playlist has two independent covers: Spotify's (from the last sync, never changed by
// VLCx) and the VLCx cover (yours: never sent to Spotify, never touched by a sync). VLCx shows yours
// when there is one. Your own playlists have just the VLCx cover.
VDialog {
    id: root

    required property var app
    property var target: ({})            // { kind: "spotify" | "own", id, name }
    readonly property Library library: app.mediaLibrary
    readonly property bool spotify: target.kind === "spotify"
    readonly property var info: {
        if (library.musicRevision < 0 || library.revision < 0) return ({})
        if (spotify) return library.spotifyPlaylist(target.id)
        const own = library.playlists().find(p => p.id === target.id)
        return own ? { customImage: own.image || "", name: own.name } : ({})
    }
    readonly property string customImage: info.customImage || ""
    readonly property string spotifyImage: info.spotifyImage || ""
    readonly property var choices: visible ? library.playlistArtChoices(spotify ? target.id : "", spotify ? -1 : target.id) : []

    function setCover(path) {
        if (spotify) library.setSpotifyPlaylistCover(target.id, path)
        else library.setPlaylistCover(target.id, path)
    }

    title: qsTr("Cover for “%1”").arg(info.name || target.name || "")
    dialogWidth: 620

    RowLayout {
        Layout.fillWidth: true
        spacing: 24
        CoverBox {
            objectName: "vlcxCover"
            caption: qsTr("VLCx cover")
            note: root.customImage !== "" ? qsTr("Yours. Shown in VLCx.")
                  : root.spotify ? qsTr("None: VLCx shows Spotify's.") : qsTr("None yet.")
            source: root.customImage
            big: true
            Layout.alignment: Qt.AlignTop
        }
        CoverBox {
            visible: root.spotify
            caption: qsTr("Spotify cover")
            note: qsTr("From Spotify; updated when you sync. Changing the VLCx cover never changes it.")
            source: root.spotifyImage
            dimmed: root.customImage !== ""
            Layout.alignment: Qt.AlignTop
        }
        Item { Layout.fillWidth: true }
    }

    RowLayout {
        spacing: 8
        VButton {
            objectName: "choosePicture"
            primary: true
            text: qsTr("Choose a picture…")
            onClicked: root.app.pickCoverFile(root.target)
        }
        VButton {
            visible: root.customImage !== ""
            text: root.spotify ? qsTr("Use Spotify's cover") : qsTr("Remove the cover")
            onClicked: root.setCover("")
        }
    }

    Label {
        visible: root.choices.length > 0
        Layout.topMargin: 6
        text: qsTr("Or use the album art of one of its songs")
        color: Theme.textMuted
        font.pixelSize: Theme.fontBody
    }
    Flow {
        Layout.fillWidth: true
        spacing: 8
        Repeater {
            model: root.choices
            delegate: AbstractButton {
                id: pick
                required property var modelData
                width: 64; height: 64
                hoverEnabled: true
                ToolTip.visible: hovered && modelData.label !== ""
                ToolTip.text: modelData.label
                onClicked: root.setCover(root.app.spotify.imageSource(modelData.url).startsWith("file:")
                                         ? root.app.spotify.imageSource(modelData.url) : modelData.url)
                background: Rectangle {
                    radius: Theme.radiusSm
                    color: Theme.raised
                    border.width: pick.hovered ? 2 : 0
                    border.color: Theme.accent
                    clip: true
                    Image { anchors.fill: parent; anchors.margins: 2; source: root.app.spotify.imageSource(pick.modelData.url)
                            fillMode: Image.PreserveAspectCrop; asynchronous: true; sourceSize: Qt.size(128, 128) }
                }
            }
        }
    }

    buttons: [
        VButton { text: qsTr("Done"); primary: true; onClicked: root.close() }
    ]

    component CoverBox: ColumnLayout {
        id: box
        property string caption
        property string note
        property string source
        property bool big: false
        property bool dimmed: false
        spacing: 6
        Label { text: box.caption; color: Theme.textStrong; font.pixelSize: Theme.fontBody; font.weight: Font.Medium }
        Rectangle {
            Layout.preferredWidth: box.big ? 180 : 120
            Layout.preferredHeight: box.big ? 180 : 120
            radius: Theme.radiusMd
            color: Theme.raised
            clip: true
            opacity: box.dimmed ? 0.55 : 1
            Image {
                anchors.fill: parent
                visible: box.source !== ""
                source: root.app.spotify.imageSource(box.source)
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                sourceSize: Qt.size(360, 360)
            }
            Icon { anchors.centerIn: parent; visible: box.source === ""; name: "music"; size: 40; color: Theme.textMuted }
        }
        Label {
            Layout.preferredWidth: box.big ? 180 : 160
            text: box.note
            wrapMode: Text.WordWrap
            color: Theme.textMuted
            font.pixelSize: Theme.fontCaption
        }
    }
}
