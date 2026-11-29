import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Network (brief §6): media servers found on the local network (UPnP/DLNA, Avahi-announced shares,
// SAP streams) that you can browse into, an address box for shares (smb://, sftp://, nfs://, ftp://),
// and saved streams: radio, cameras, IPTV playlists.
Item {
    id: root

    required property Library library
    required property var app
    readonly property NetworkBrowser net: app.network
    readonly property var saved: { library.revision; return library.streams() }
    readonly property url parsed: AppUtils.mediaUrlFromText(urlField.text)

    // Browsing state: a trail of { name, url }; empty = the overview.
    property var trail: []
    property var listing: []
    property bool loading: false
    property string error: ""

    function openLocation(name, url) {
        trail = trail.concat([{ name: name, url: url }])
        load(url)
    }
    function load(url) {
        loading = true
        error = ""
        listing = []
        net.browse(url)
    }
    function up(index) {   // go back to trail[index], or the overview when index < 0
        if (index < 0) { trail = []; net.cancelBrowse(); loading = false; return }
        trail = trail.slice(0, index + 1)
        load(trail[index].url)
    }
    function playFrom(index) {
        const media = listing.filter(i => i.type === "media")
        const start = media.indexOf(listing[index])
        root.app.player.playList(media.map(i => i.url), Math.max(0, start))
        root.app.closeLibrary()
    }

    Connections {
        target: root.net
        function onBrowsed(url, items, error) {
            if (root.trail.length === 0 || url.toString() !== root.trail[root.trail.length - 1].url.toString()) return
            root.loading = false
            root.error = error
            root.listing = items.slice().sort((a, b) => (a.type === b.type ? a.name.localeCompare(b.name, undefined, { numeric: true })
                                                                              : (a.type === "folder" ? -1 : 1)))
        }
    }
    // Look for servers while this page is open.
    Component.onCompleted: net.startDiscovery()
    Component.onDestruction: net.stopDiscovery()

    // ---- Overview ---------------------------------------------------------------------------------
    Flickable {
        anchors.fill: parent
        visible: root.trail.length === 0
        contentHeight: overview.implicitHeight + 48
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: overview
            x: 24
            y: 20
            width: parent.width - 48
            spacing: 24

            // On your network
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8
                RowLayout {
                    Label { text: qsTr("On your network"); color: Theme.textStrong; font.pixelSize: Theme.fontHeader; font.weight: Font.Medium }
                    Label {
                        Layout.leftMargin: 8
                        text: root.net.discovering ? qsTr("Looking for servers…  ·  %1").arg(root.net.services.map(s => s.label).join(", ")) : ""
                        color: Theme.textMuted
                        font.pixelSize: Theme.fontCaption
                    }
                }
                Label {
                    visible: root.net.servers.length === 0
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("No media servers found yet. Servers such as Plex, Jellyfin, Kodi or a NAS appear here when they share media over UPnP/DLNA.")
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontBody
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: root.net.servers
                        delegate: AbstractButton {
                            id: server
                            required property var modelData
                            width: 220
                            height: 64
                            hoverEnabled: true
                            focusPolicy: Qt.TabFocus
                            onClicked: root.openLocation(modelData.name, modelData.url)
                            background: Rectangle { radius: Theme.radiusMd; color: server.hovered ? Theme.raised : Theme.surface
                                                    border.width: server.visualFocus ? 2 : 0; border.color: Theme.accent }
                            contentItem: RowLayout {
                                spacing: 10
                                Icon { Layout.leftMargin: 10; name: "network"; size: 22; color: Theme.text; accentColor: Theme.accent }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 0
                                    Label { Layout.fillWidth: true; text: server.modelData.name; elide: Text.ElideRight; color: Theme.textStrong; font.pixelSize: Theme.fontBody }
                                    Label { text: server.modelData.service.toUpperCase(); color: Theme.textMuted; font.pixelSize: Theme.fontCaption }
                                }
                            }
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    spacing: 8
                    VTextField {
                        id: shareField
                        Layout.fillWidth: true
                        placeholderText: qsTr("Browse an address: smb://nas/videos, sftp://server/media, nfs://…, ftp://…")
                        onAccepted: browseShare.clicked()
                    }
                    VButton {
                        id: browseShare
                        text: qsTr("Browse")
                        enabled: AppUtils.mediaUrlFromText(shareField.text).toString().length > 0
                        onClicked: {
                            const url = AppUtils.mediaUrlFromText(shareField.text)
                            root.openLocation(url.host || url.toString(), url)
                        }
                    }
                }
            }

            // Saved streams
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: form.implicitHeight + 32
                radius: Theme.radiusLg
                color: Theme.surface
                ColumnLayout {
                    id: form
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
                    spacing: 10
                    Label { text: qsTr("Save a stream"); color: Theme.textStrong; font.pixelSize: Theme.fontHeader }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("Web streams, radio stations, cameras, or a playlist link (.m3u) such as a list of public TV channels.")
                        color: Theme.textMuted
                        font.pixelSize: Theme.fontCaption
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        VTextField { id: urlField; Layout.fillWidth: true; placeholderText: "https://…   rtsp://…" }
                        VTextField { id: titleField; implicitWidth: 180; placeholderText: qsTr("Name (optional)") }
                        VButton {
                            text: qsTr("Save")
                            primary: true
                            enabled: root.parsed.toString().length > 0
                            onClicked: {
                                if (root.library.addStream(root.parsed, titleField.text)) {
                                    urlField.text = ""
                                    titleField.text = ""
                                }
                            }
                        }
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label {
                    visible: root.saved.length === 0
                    text: qsTr("No saved streams yet")
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontBody
                }
                Repeater {
                    model: root.saved
                    delegate: AbstractButton {
                        id: row
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: 52
                        hoverEnabled: true
                        onClicked: { root.app.player.openUrls([modelData.url]); root.app.closeLibrary() }
                        background: Rectangle { radius: Theme.radiusSm; color: row.hovered ? Theme.raised : "transparent" }
                        contentItem: RowLayout {
                            spacing: 12
                            Icon { Layout.leftMargin: 8; name: "stream"; size: 20; color: Theme.text; accentColor: Theme.accent }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Label { Layout.fillWidth: true; text: row.modelData.title; elide: Text.ElideRight; color: Theme.textStrong; font.pixelSize: Theme.fontBody }
                                Label { Layout.fillWidth: true; text: row.modelData.url.toString(); elide: Text.ElideMiddle; color: Theme.textMuted; font.pixelSize: Theme.fontCaption }
                            }
                            IconButton { iconName: "addQueue"; tip: qsTr("Add to queue"); onClicked: root.app.player.enqueue([row.modelData.url]) }
                            IconButton {
                                readonly property bool pinned: { root.library.revision; return root.library.isPinned("stream", row.modelData.url.toString()) }
                                iconName: "pin"
                                active: pinned
                                tip: pinned ? qsTr("Unpin") : qsTr("Pin to sidebar")
                                onClicked: pinned ? root.library.unpin("stream", row.modelData.url.toString())
                                                  : root.library.pin("stream", row.modelData.url.toString(), row.modelData.title)
                            }
                            IconButton { iconName: "close"; tip: qsTr("Remove"); onClicked: root.library.removeStream(row.modelData.id) }
                        }
                    }
                }
            }
        }
    }

    // ---- Browsing a server or share -------------------------------------------------------------
    ColumnLayout {
        anchors.fill: parent
        visible: root.trail.length > 0
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 12
            spacing: 4
            IconButton { iconName: "back"; tip: qsTr("Up"); onClicked: root.up(root.trail.length - 2) }
            AbstractButton {
                hoverEnabled: true
                onClicked: root.up(-1)
                contentItem: Label { text: qsTr("Network"); color: parent.hovered ? Theme.textStrong : Theme.text; font.pixelSize: Theme.fontHeader }
                background: Item {}
            }
            Repeater {
                model: root.trail
                delegate: Row {
                    required property var modelData
                    required property int index
                    spacing: 4
                    Icon { anchors.verticalCenter: parent.verticalCenter; name: "chevron"; size: 12; color: Theme.textMuted }
                    AbstractButton {
                        hoverEnabled: true
                        onClicked: root.up(index)
                        contentItem: Label {
                            text: modelData.name
                            color: index === root.trail.length - 1 || parent.hovered ? Theme.textStrong : Theme.text
                            font.pixelSize: Theme.fontHeader
                            font.weight: index === root.trail.length - 1 ? Font.DemiBold : Font.Normal
                        }
                        background: Item {}
                    }
                }
            }
            Item { Layout.fillWidth: true }
            VButton {
                text: qsTr("Play all")
                enabled: root.listing.some(i => i.type === "media")
                onClicked: root.playFrom(root.listing.findIndex(i => i.type === "media"))
            }
        }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.border }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Label {
                anchors.centerIn: parent
                visible: root.loading || root.error.length > 0 || (root.listing.length === 0 && !root.loading)
                text: root.loading ? qsTr("Opening…") : root.error.length > 0 ? root.error : qsTr("Nothing to play here")
                color: root.error.length > 0 ? Theme.accent : Theme.textMuted
                font.pixelSize: Theme.fontHeader
            }
            ListView {
                anchors.fill: parent
                anchors.margins: 12
                clip: true
                spacing: 2
                model: root.listing
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                delegate: AbstractButton {
                    id: entry
                    required property var modelData
                    required property int index
                    width: ListView.view.width - 12
                    implicitHeight: 40
                    hoverEnabled: true
                    focusPolicy: Qt.TabFocus
                    onClicked: modelData.type === "folder" ? root.openLocation(modelData.name, modelData.url) : root.playFrom(index)
                    background: Rectangle { radius: Theme.radiusSm; color: entry.hovered ? Theme.raised : "transparent"
                                            border.width: entry.visualFocus ? 2 : 0; border.color: Theme.accent }
                    contentItem: RowLayout {
                        spacing: 12
                        Icon {
                            Layout.leftMargin: 8
                            name: entry.modelData.type === "folder" ? "open"
                                : /\.(mp3|flac|ogg|opus|m4a|wav|aac|wma)$/i.test(entry.modelData.name) ? "music" : "video"
                            size: 18
                            color: Theme.text
                            accentColor: Theme.accent
                        }
                        Label { Layout.fillWidth: true; text: entry.modelData.name; elide: Text.ElideMiddle; color: Theme.textStrong; font.pixelSize: Theme.fontBody }
                        IconButton {
                            visible: entry.modelData.type === "media"
                            iconName: "addQueue"
                            tip: qsTr("Add to queue")
                            onClicked: root.app.player.enqueue([entry.modelData.url])
                        }
                    }
                }
            }
        }
    }
}
