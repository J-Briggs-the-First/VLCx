import QtQuick
import QtQuick.Controls
import VLCx

// Picture for a library item: video frame or album art, asked for lazily (only items on screen
// get thumbnails), with the watch-progress line and duration badge from "Player-2.png".
Rectangle {
    id: root

    required property var item
    required property Library library
    property string source: ""
    property bool showProgress: true
    property bool showDuration: true

    readonly property bool isFolder: item.type === "folder"
    // "42:05" or "1:02:03"
    function durationText(ms) {
        const s = Math.round(ms / 1000)
        const h = Math.floor(s / 3600), m = Math.floor((s % 3600) / 60), sec = s % 60
        return (h > 0 ? h + ":" + String(m).padStart(2, "0") : m) + ":" + String(sec).padStart(2, "0")
    }
    readonly property real progress: item.watched ? 1 : (item.durationMs > 0 ? Math.min(1, item.positionMs / item.durationMs) : 0)

    radius: Theme.radiusSm
    color: Theme.video
    clip: true

    Component.onCompleted: {
        if (item.thumb)
            source = item.thumb          // albums, artists and genres carry their cover
        else if (item.type === "media" && item.path)
            source = library.thumbnail(item.path)
    }
    Connections {
        target: root.library
        function onThumbnailReady(path, image) { if (path === root.item.path) root.source = image }
    }

    Image {
        anchors.fill: parent
        visible: root.source.length > 0
        source: root.source.length > 0 ? AppUtils.localFileUrl(root.source) : ""
        fillMode: root.item.kind === "audio" ? Image.PreserveAspectFit : Image.PreserveAspectCrop
        asynchronous: true
        sourceSize.width: 384
    }

    Icon {
        anchors.centerIn: parent
        visible: root.source.length === 0
        name: root.isFolder ? "open" : (root.item.kind === "audio" ? "music" : "video")
        size: Math.min(root.width, root.height) * 0.3
        color: Theme.track
        accentColor: Theme.track
    }

    Rectangle { // duration badge
        visible: root.showDuration && root.item.type === "media" && root.item.durationMs > 0 && root.width > 120
        anchors { right: parent.right; bottom: parent.bottom; margins: 6 }
        width: durationLabel.implicitWidth + 8
        height: 18
        radius: 3
        color: "#CC000000"
        Label {
            id: durationLabel
            anchors.centerIn: parent
            text: root.durationText(root.item.durationMs)
            color: "#FFFFFF"
            font.pixelSize: 10
        }
    }

    Rectangle { // watch progress, full width when watched
        visible: root.showProgress && !root.isFolder && root.progress > 0
        anchors { left: parent.left; bottom: parent.bottom }
        height: 3
        width: parent.width * root.progress
        color: Theme.accent
    }
}
