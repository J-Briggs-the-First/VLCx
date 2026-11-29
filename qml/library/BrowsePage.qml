import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Folder contents as a grid (default, "Player-2.png") or a list. Folders open; media plays and
// queues the rest of the list after it (brief §6: binge the next episode without setting up a queue).
Item {
    id: root

    required property var items
    required property Library library
    required property var app
    required property ItemMenu menu
    property string viewMode: "grid"
    property bool showWhen: false
    property int playlistId: -1
    property url currentUrl
    property string emptyText: qsTr("Nothing here yet")
    signal openFolder(string path)

    function activate(index) {
        const it = items[index]
        if (it.type !== "media") root.openFolder(it.location || it.path)   // folder, album, artist, genre
        else root.app.playItems(items, index)
    }
    function showMenu(item, index, target, x, y) {
        menu.item = item
        menu.items = items
        menu.index = index
        menu.playlistId = playlistId
        menu.popup(target, x, y)
    }

    Label {
        anchors.centerIn: parent
        visible: root.items.length === 0
        text: root.emptyText
        color: Theme.textMuted
        font.pixelSize: Theme.fontHeader
    }

    GridView {
        id: grid
        anchors.fill: parent
        anchors.margins: 12
        visible: root.viewMode === "grid"
        clip: true
        model: root.viewMode === "grid" ? root.items : []
        readonly property int columns: Math.max(2, Math.floor(width / 230))
        cellWidth: width / columns
        cellHeight: (cellWidth - 12) * 9 / 16 + 64
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        delegate: MediaTile {
            required property var modelData
            required property int index
            width: grid.cellWidth - 6
            height: grid.cellHeight - 6
            item: modelData
            library: root.library
            current: modelData.url !== undefined && modelData.url.toString() === root.currentUrl.toString()
            onClicked: root.activate(index)
            onMenuRequested: (x, y) => root.showMenu(modelData, index, this, x, y)
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        anchors.margins: 12
        visible: root.viewMode === "list"
        clip: true
        spacing: 2
        model: root.viewMode === "list" ? root.items : []
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        delegate: MediaRow {
            required property var modelData
            required property int index
            width: list.width - 12
            item: modelData
            library: root.library
            showWhen: root.showWhen
            current: modelData.url !== undefined && modelData.url.toString() === root.currentUrl.toString()
            onClicked: root.activate(index)
            onMenuRequested: (x, y) => root.showMenu(modelData, index, this, x, y)
        }
    }
}
