import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Network (brief §6): saved streams, internet radio, IPTV playlists. Adding an M3U link saves the
// whole channel list; playing it fills the queue with its channels.
ColumnLayout {
    id: root

    required property Library library
    required property var app
    readonly property var saved: { library.revision; return library.streams() }
    readonly property url parsed: AppUtils.mediaUrlFromText(urlField.text)

    spacing: 12

    Rectangle {
        Layout.fillWidth: true
        Layout.margins: 24
        Layout.bottomMargin: 0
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

    Label {
        Layout.leftMargin: 24
        visible: root.saved.length === 0
        text: qsTr("No saved streams yet")
        color: Theme.textMuted
        font.pixelSize: Theme.fontBody
    }

    ListView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.leftMargin: 24
        Layout.rightMargin: 24
        clip: true
        spacing: 2
        model: root.saved
        delegate: AbstractButton {
            id: row
            required property var modelData
            width: ListView.view.width
            implicitHeight: 52
            hoverEnabled: true
            onClicked: { root.app.player.openUrls([modelData.url]); root.app.closeLibrary() }
            background: Rectangle { radius: Theme.radiusSm; color: row.hovered ? Theme.raised : "transparent" }
            contentItem: RowLayout {
                spacing: 12
                Icon { Layout.leftMargin: 8; name: "network"; size: 20; color: Theme.text; accentColor: Theme.accent }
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
