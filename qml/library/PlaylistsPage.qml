import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Playlists (brief §6): saved collections, separate from the queue. "playlists" shows them all,
// "playlist:<id>" one of them.
Item {
    id: root

    required property Library library
    required property var app
    required property ItemMenu menu
    required property string location
    property string viewMode: "list"

    readonly property int playlistId: location.startsWith("playlist:") ? parseInt(location.split(":")[1]) : -1
    readonly property var all: { library.revision; return library.playlists() }
    readonly property var current: all.find(p => p.id === playlistId) || null
    readonly property var entries: { library.revision; return playlistId >= 0 ? library.playlistItems(playlistId) : [] }

    // --- All playlists
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        visible: root.playlistId < 0
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("Collections you keep. The queue is what plays now; a playlist is saved for later.")
                color: Theme.textMuted
                font.pixelSize: Theme.fontBody
                wrapMode: Text.WordWrap
            }
            VButton { text: qsTr("New playlist…"); primary: true; onClicked: root.app.newPlaylist([]) }
        }
        Label {
            visible: root.all.length === 0
            Layout.topMargin: 40
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("No playlists yet. Save the queue as one, or use “Add to playlist” on anything in your library.")
            color: Theme.textMuted
            font.pixelSize: Theme.fontBody
        }
        GridLayout {
            Layout.fillWidth: true
            columns: Math.max(2, Math.floor(width / 220))
            columnSpacing: 10
            rowSpacing: 10
            Repeater {
                model: root.all
                delegate: AbstractButton {
                    id: card
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: 96
                    hoverEnabled: true
                    focusPolicy: Qt.TabFocus
                    onClicked: root.app.openLibrary("playlist:" + modelData.id)
                    background: Rectangle { radius: Theme.radiusMd; color: card.hovered ? Theme.raised : Theme.surface; border.width: card.visualFocus ? 2 : 0; border.color: Theme.accent }
                    contentItem: RowLayout {
                        spacing: 12
                        Icon { Layout.leftMargin: 8; name: "queue"; size: 28; color: Theme.text; accentColor: Theme.accent }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Label { Layout.fillWidth: true; text: card.modelData.name; elide: Text.ElideRight; color: Theme.textStrong; font.pixelSize: Theme.fontHeader }
                            Label { text: qsTr("%n item(s)", "", card.modelData.count); color: Theme.textMuted; font.pixelSize: Theme.fontCaption }
                        }
                    }
                }
            }
        }
        Item { Layout.fillHeight: true }
    }

    // --- One playlist
    ColumnLayout {
        anchors.fill: parent
        visible: root.playlistId >= 0
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 16
            spacing: 8
            VTextField {
                id: nameField
                Layout.fillWidth: true
                font.pixelSize: Theme.fontTitle - 2
                text: root.current ? root.current.name : ""
                background: Rectangle { color: nameField.activeFocus ? Theme.video : "transparent"; radius: Theme.radiusSm }
                onEditingFinished: if (root.current && text.trim() !== root.current.name) root.library.renamePlaylist(root.playlistId, text)
                ToolTip.visible: hovered && !activeFocus
                ToolTip.text: qsTr("Click to rename")
            }
            VButton { text: qsTr("Play all"); primary: true; enabled: root.entries.length > 0; onClicked: root.app.playItems(root.entries, 0) }
            VButton { text: qsTr("Add to queue"); enabled: root.entries.length > 0
                      onClicked: { root.app.player.enqueue(root.library.playlistUrls(root.playlistId)); root.app.act(qsTr("Playlist added to the queue"), "") } }
            VButton { text: qsTr("Delete"); onClicked: { root.library.deletePlaylist(root.playlistId); root.app.openLibrary("playlists") } }
        }
        BrowsePage {
            Layout.fillWidth: true
            Layout.fillHeight: true
            items: root.entries
            library: root.library
            app: root.app
            menu: root.menu
            viewMode: root.viewMode
            playlistId: root.playlistId
            currentUrl: root.app.player.currentUrl
            emptyText: qsTr("This playlist is empty")
        }
    }
}
