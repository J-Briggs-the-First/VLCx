import QtQuick
import QtQuick.Controls
import VLCx

// Menu for a library item (right-click, or ⋯ on hover). One instance is shared: set item/items/index,
// then popup().
VMenu {
    id: root

    required property var app
    required property Library library
    property var item: ({})
    property var items: []          // the list the item is in (Play queues the rest of it)
    property int index: -1
    property int playlistId: -1     // set when the item is inside a playlist

    readonly property bool isFolder: item.type !== undefined && item.type !== "media"   // folder, album, artist, genre
    readonly property string target: item.location || item.path || ""

    menuWidth: 250

    VMenuItem {
        text: root.isFolder ? qsTr("Play all") : qsTr("Play")
        iconName: "play"
        onTriggered: root.isFolder ? root.app.playFolder(root.target) : root.app.playItems(root.items, root.index)
    }
    VMenuItem {
        text: qsTr("Play next")
        iconName: "playNext"
        onTriggered: root.app.queueItem(root.item, true)
    }
    VMenuItem {
        text: qsTr("Add to queue")
        iconName: "addQueue"
        onTriggered: root.app.queueItem(root.item, false)
    }
    ChoiceMenu {
        title: qsTr("Add to playlist")
        iconName: "queue"
        model: { root.library.revision; return root.library.playlists() }
        valueRole: "id"
        emptyText: qsTr("No playlists yet")
        onChosen: (id) => root.app.addToPlaylist(id, root.item)
        VMenuSeparator {}
        VMenuItem { text: qsTr("New playlist…"); iconName: "plus"; onTriggered: root.app.newPlaylist([root.item]) }
    }
    VMenuSeparator {}
    VMenuItem {
        visible: !root.isFolder
        height: visible ? implicitHeight : 0
        text: root.item.watched ? qsTr("Mark as not watched") : qsTr("Mark as watched")
        iconName: "watched"
        onTriggered: root.library.setWatched(root.item.url, !root.item.watched)
    }
    VMenuItem {
        visible: root.item.type === "folder"
        height: visible ? implicitHeight : 0
        readonly property bool pinned: { root.library.revision; return root.library.isPinned("folder", root.item.path || "") }
        text: pinned ? qsTr("Unpin from sidebar") : qsTr("Pin to sidebar")
        iconName: "pin"
        onTriggered: pinned ? root.library.unpin("folder", root.item.path) : root.library.pin("folder", root.item.path, root.item.name)
    }
    VMenuItem {
        visible: root.playlistId >= 0
        height: visible ? implicitHeight : 0
        text: qsTr("Remove from playlist")
        iconName: "close"
        onTriggered: root.library.removeFromPlaylist(root.playlistId, root.item.pos)
    }
}
