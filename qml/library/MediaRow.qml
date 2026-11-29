import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// List-view row: small picture, name, details (duration, last played or item count), progress.
AbstractButton {
    id: root

    required property var item
    required property Library library
    property bool current: false
    property bool showWhen: false     // "3 min ago" instead of artist/folder (Recent)
    property int thumbWidth: 96
    signal menuRequested(real x, real y)

    readonly property bool isFolder: item.type !== "media"   // folders, albums, artists, genres

    implicitHeight: thumbWidth * 9 / 16 + 12
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Accessible.name: item.name
    padding: 6

    background: Rectangle {
        radius: Theme.radiusSm
        color: root.current ? Theme.accentSoft : (root.hovered ? Theme.raised : "transparent")
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.accent
    }

    contentItem: RowLayout {
        spacing: 12
        Thumb {
            Layout.preferredWidth: root.thumbWidth
            Layout.preferredHeight: root.thumbWidth * 9 / 16
            item: root.item
            library: root.library
            showDuration: false
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Label {
                Layout.fillWidth: true
                text: root.isFolder ? root.item.name : (root.item.title || root.item.name)
                elide: Text.ElideMiddle
                color: root.current ? Theme.accent : (!root.isFolder && root.item.watched ? Theme.textMuted : Theme.textStrong)
                font.pixelSize: Theme.fontBody
            }
            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                elide: Text.ElideRight
                color: Theme.textMuted
                font.pixelSize: Theme.fontCaption
                text: {
                    if (root.item.type === "album") return root.item.artist
                    if (root.isFolder)
                        return root.item.count >= 0 ? qsTr("%n item(s)", "", root.item.count) : qsTr("Folder")
                    const parts = []
                    if (root.showWhen && root.item.lastPlayed > 0) parts.push(AppUtils.timeAgo(root.item.lastPlayed))
                    if (root.item.track > 0) parts.push(qsTr("Track %1").arg(root.item.track))
                    if (root.item.artist) parts.push(root.item.artist)
                    if (root.item.watched) parts.push(qsTr("Watched"))
                    else if (root.item.positionMs > 0 && root.item.durationMs > 0)
                        parts.push(qsTr("%1 left").arg(root.remaining()))
                    return parts.join("  ·  ")
                }
            }
        }
        // ♥ for songs (phase 8: Liked songs)
        IconButton {
            objectName: "likeButton"
            visible: root.item.kind === "audio" && root.item.type === "media" && (root.hovered || root.current || root.item.liked === true)
            iconName: root.item.liked ? "heartFilled" : "heart"
            active: root.item.liked === true
            tip: root.item.liked ? qsTr("Remove from Liked songs") : qsTr("Add to Liked songs")
            onClicked: root.library.setLiked(root.item.path, !root.item.liked)
        }
        Label {
            visible: !root.isFolder && root.item.durationMs > 0
            text: root.duration(root.item.durationMs)
            color: Theme.textMuted
            font.pixelSize: Theme.fontCaption
        }
        IconButton {
            iconName: "more"
            tip: qsTr("More")
            opacity: root.hovered || root.current ? 1 : 0
            onClicked: root.menuRequested(x + width / 2, y + height)
        }
    }

    function duration(ms) {
        const s = Math.round(ms / 1000)
        const h = Math.floor(s / 3600), m = Math.floor((s % 3600) / 60), sec = s % 60
        return (h > 0 ? h + ":" + String(m).padStart(2, "0") : m) + ":" + String(sec).padStart(2, "0")
    }
    function remaining() {
        const left = Math.max(0, root.item.durationMs - root.item.positionMs)
        return left >= 60000 ? Math.round(left / 60000) + " min" : Math.round(left / 1000) + " s"
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: (point) => root.menuRequested(point.position.x, point.position.y)
    }
}
