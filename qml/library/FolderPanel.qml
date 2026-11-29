import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Compact library beside the video (brief §6): click the show/folder name at the top and the other
// episodes are right there, with what you've watched, "so you never have to leave the video".
Rectangle {
    id: root

    required property VlcPlayer player
    required property Library library
    required property var app
    signal closeRequested()

    property string location: AppUtils.folderOf(player.currentUrl)
    // Only while shown: hidden, it would re-read the playing song's folder (maybe thousands of files)
    // on every song change and history update.
    readonly property var items: visible && library.revision >= 0 && location.length > 0 ? library.browse(location, "name") : []
    readonly property string parentFolder: location.length > 1 ? location.substring(0, location.lastIndexOf("/")) || "/" : ""

    // Follow the playing item to its folder when it changes.
    Connections {
        target: root.player
        function onMediaChanged() { root.location = AppUtils.folderOf(root.player.currentUrl) }
    }

    color: Theme.surface
    Rectangle { anchors { left: parent.left; top: parent.top; bottom: parent.bottom } width: 1; color: Theme.border }

    ItemMenu { id: itemMenu; app: root.app; library: root.library }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 1
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 44
            color: Theme.video
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 4
                anchors.rightMargin: 4
                spacing: 4
                IconButton {
                    iconName: "back"
                    tip: qsTr("Up one folder")
                    enabled: root.parentFolder.length > 0 && root.parentFolder !== root.location
                    onClicked: root.location = root.parentFolder
                }
                Label {
                    Layout.fillWidth: true
                    text: root.location.split("/").pop() || root.location
                    elide: Text.ElideMiddle
                    color: Theme.textStrong
                    font.pixelSize: Theme.fontBody
                }
                IconButton { iconName: "library"; tip: qsTr("Open in the library") + "  ·  Ctrl+L"; onClicked: root.app.openLibrary(root.location) }
                IconButton { iconName: "close"; tip: qsTr("Close"); onClicked: root.closeRequested() }
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 2
            topMargin: 6
            model: root.items
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            delegate: MediaRow {
                required property var modelData
                required property int index
                width: list.width - 12
                x: 6
                thumbWidth: 80
                item: modelData
                library: root.library
                current: modelData.url !== undefined && modelData.url.toString() === root.player.currentUrl.toString()
                onClicked: modelData.type === "folder" ? root.location = modelData.path : root.app.playItems(root.items, index, true)
                onMenuRequested: (x, y) => {
                    itemMenu.item = modelData; itemMenu.items = root.items; itemMenu.index = index; itemMenu.playlistId = -1
                    itemMenu.popup(this, x, y)
                }
            }
            Label {
                anchors.centerIn: parent
                visible: list.count === 0
                text: root.location.length > 0 ? qsTr("No audio or video here") : qsTr("Not a local file")
                color: Theme.textMuted
                font.pixelSize: Theme.fontBody
            }
        }
    }
}
