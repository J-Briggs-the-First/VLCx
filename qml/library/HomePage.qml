import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import VLCx

// Home (brief §6): "instead of this blank cone, you come back to VLC and see a full media library
// ready to continue wherever you left off". Continue watching first, then what's new, playlists
// and streams. With nothing added yet, it offers the usual folders.
Flickable {
    id: root

    required property Library library
    required property var app
    required property ItemMenu menu

    readonly property var continuing: { library.revision; return library.continueWatching(20) }
    readonly property var added: { library.revision; return library.recentlyAdded(20) }
    readonly property var lists: { library.revision; return library.playlists() }
    readonly property var savedStreams: { library.revision; return library.streams() }

    contentHeight: column.implicitHeight + 32
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    component Shelf: ColumnLayout {
        id: shelf
        property string title
        property var items: []
        property bool list: false
        Layout.fillWidth: true
        spacing: 8
        visible: items.length > 0
        Label { text: shelf.title; color: Theme.textStrong; font.pixelSize: Theme.fontHeader; font.weight: Font.Medium }
        ListView {
            id: row
            Layout.fillWidth: true
            Layout.preferredHeight: 196
            orientation: ListView.Horizontal
            spacing: 8
            clip: true
            model: shelf.items
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.horizontal: ScrollBar {}
            delegate: MediaTile {
                required property var modelData
                required property int index
                width: 240
                height: 186
                item: modelData
                library: root.library
                onClicked: root.app.playItems(shelf.items, index)
                onMenuRequested: (x, y) => {
                    root.menu.item = modelData; root.menu.items = shelf.items; root.menu.index = index; root.menu.playlistId = -1
                    root.menu.popup(this, x, y)
                }
            }
        }
    }

    ColumnLayout {
        id: column
        x: 24
        y: 16
        width: root.width - 48
        spacing: 28

        // --- First run: nothing added yet
        Rectangle {
            Layout.fillWidth: true
            visible: root.library.empty
            implicitHeight: welcome.implicitHeight + 48
            radius: Theme.radiusLg
            color: Theme.surface
            ColumnLayout {
                id: welcome
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 24 }
                spacing: 10
                Label { text: qsTr("Your library"); color: Theme.textStrong; font.pixelSize: Theme.fontTitle }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Theme.text
                    font.pixelSize: Theme.fontBody
                    text: qsTr("Add the folders where you keep videos and music. VLCx lists them with thumbnails, remembers where you stopped, and keeps the files where they are.")
                }
                Flow {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    spacing: 8
                    VButton {
                        readonly property string folder: AppUtils.standardFolder("videos")
                        visible: folder.length > 0
                        primary: true
                        text: qsTr("Add %1").arg(folder.split("/").pop())
                        onClicked: root.library.addRoot(AppUtils.localFileUrl(folder), "video")
                    }
                    VButton {
                        readonly property string folder: AppUtils.standardFolder("music")
                        visible: folder.length > 0
                        text: qsTr("Add %1").arg(folder.split("/").pop())
                        onClicked: root.library.addRoot(AppUtils.localFileUrl(folder), "music")
                    }
                    VButton { text: qsTr("Choose a video folder…"); onClicked: root.app.addLibraryFolder("video") }
                    VButton { text: qsTr("Choose a music folder…"); onClicked: root.app.addLibraryFolder("music") }
                }
            }
        }

        Shelf { title: qsTr("Continue watching"); items: root.continuing }
        Shelf { title: qsTr("Recently added"); items: root.added }

        ColumnLayout {
            Layout.fillWidth: true
            visible: root.lists.length > 0
            spacing: 8
            Label { text: qsTr("Playlists"); color: Theme.textStrong; font.pixelSize: Theme.fontHeader; font.weight: Font.Medium }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                Repeater {
                    model: root.lists
                    delegate: VButton {
                        required property var modelData
                        text: modelData.name + "  ·  " + modelData.count
                        onClicked: root.app.openLibrary("playlist:" + modelData.id)
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            visible: root.savedStreams.length > 0
            spacing: 8
            Label { text: qsTr("Network streams"); color: Theme.textStrong; font.pixelSize: Theme.fontHeader; font.weight: Font.Medium }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                Repeater {
                    model: root.savedStreams
                    delegate: VButton {
                        required property var modelData
                        text: modelData.title
                        onClicked: { root.app.player.openUrls([modelData.url]); root.app.closeLibrary() }
                    }
                }
            }
        }

        Label {
            Layout.fillWidth: true
            visible: !root.library.empty && root.continuing.length === 0 && root.added.length === 0
            horizontalAlignment: Text.AlignHCenter
            text: root.library.scanning ? qsTr("Scanning your folders…") : qsTr("Your folders don't contain any audio or video yet.")
            color: Theme.textMuted
            font.pixelSize: Theme.fontHeader
        }
    }
}
