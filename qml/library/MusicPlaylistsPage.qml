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

    readonly property var spotify: library.revision >= 0 ? library.spotifyPlaylists() : []
    readonly property var own: library.revision >= 0 ? library.playlists() : []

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
            Label { text: qsTr("From Spotify"); color: Theme.textStrong; font.pixelSize: Theme.fontHeader; font.weight: Font.Medium }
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
                    required property var modelData
                    objectName: "spotifyTile"
                    title: modelData.name
                    image: modelData.image
                    liked: modelData.id === "liked"
                    line: qsTr("%1 of %2 on this computer").arg(modelData.found + modelData.check).arg(modelData.count)
                    missing: modelData.missing
                    onClicked: root.open(modelData.location)
                }
            }
        }

        // ---- Your playlists
        Label {
            Layout.topMargin: 16
            text: qsTr("Your playlists")
            color: Theme.textStrong
            font.pixelSize: Theme.fontHeader
            font.weight: Font.Medium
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
                    required property var modelData
                    title: modelData.name
                    line: qsTr("%n item(s)", "", modelData.count)
                    onClicked: root.open("playlist:" + modelData.id)
                }
            }
        }
    }

    component PlaylistTile: AbstractButton {
        id: tile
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
