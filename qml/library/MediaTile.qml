import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Grid tile for a folder or a media item, as in "Player-2.png": 16:9 picture, name underneath,
// watched items dimmed with a full progress line. Click plays (or opens a folder); right-click or
// the ⋯ on hover opens the item menu.
AbstractButton {
    id: root

    required property var item
    required property Library library
    property bool current: false
    signal menuRequested(real x, real y)

    readonly property bool isFolder: item.type !== "media"   // folders, albums, artists, genres

    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Accessible.name: item.name
    padding: 6

    background: Rectangle {
        radius: Theme.radiusMd
        color: root.hovered ? Theme.raised : "transparent"
        border.width: root.visualFocus || root.current ? 2 : 0
        border.color: Theme.accent
    }

    contentItem: ColumnLayout {
        spacing: 6
        Thumb {
            id: thumb
            Layout.fillWidth: true
            Layout.preferredHeight: width * 9 / 16
            item: root.item
            library: root.library

            Rectangle { // hover: play hint
                anchors.centerIn: parent
                visible: root.hovered && !root.isFolder
                width: 44; height: 30
                radius: Theme.radiusSm
                color: Theme.handle
                Icon { anchors.centerIn: parent; name: "play"; size: 16; color: Theme.video }
            }
            IconButton {
                anchors { top: parent.top; right: parent.right; margins: 4 }
                visible: root.hovered
                iconName: "more"
                tip: qsTr("More")
                background: Rectangle { radius: Theme.radiusSm; color: "#CC000000" }
                onClicked: root.menuRequested(x + width / 2, y + height)
            }
        }
        Label {
            Layout.fillWidth: true
            text: root.isFolder ? root.item.name : (root.item.title || root.item.name)
            font.weight: root.item.type === "album" ? Font.Medium : Font.Normal
            elide: Text.ElideRight
            color: root.current ? Theme.accent : (!root.isFolder && root.item.watched ? Theme.textMuted : Theme.textStrong)
            font.pixelSize: Theme.fontBody
        }
        Label {
            Layout.fillWidth: true
            Layout.topMargin: -4
            visible: text.length > 0
            elide: Text.ElideRight
            color: Theme.textMuted
            font.pixelSize: Theme.fontCaption
            text: {
                const it = root.item
                switch (it.type) {
                case "album": return it.artist + (it.year ? "  ·  " + it.year : "")
                case "artist": return qsTr("%n album(s)", "", it.albums) + "  ·  " + qsTr("%n song(s)", "", it.count)
                case "genre": return qsTr("%n song(s)", "", it.count)
                case "folder": return it.count >= 0 ? qsTr("%n item(s)", "", it.count)
                               + (it.watchedCount > 0 ? "  ·  " + qsTr("%1 watched").arg(it.watchedCount) : "") : ""
                default: return it.artist ? it.artist + (it.album ? " — " + it.album : "") : ""
                }
            }
        }
        Item { Layout.fillHeight: true }   // keep tiles top-aligned whatever their text
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: (point) => root.menuRequested(point.position.x, point.position.y)
    }
}
