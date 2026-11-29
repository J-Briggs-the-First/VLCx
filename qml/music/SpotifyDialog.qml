import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Spotify: connect, choose what to import, say where your music is, import (phase 8, docs/roadmap.md).
//   1 Connect   what VLCx reads (read only) and the one-time app registration Spotify requires
//   2 Choose    Liked Songs and your playlists, with counts
//   3 Music     the library's music folders (add more here)
//   4 Import    progress, then found / to check / missing per playlist
// Nothing happens until you press Connect; Disconnect forgets the account (guardrails/07).
VDialog {
    id: root

    required property var app
    readonly property SpotifyAccount spotify: app.spotify
    readonly property Library library: app.mediaLibrary
    property string step: "connect"            // connect | choose | music | importing | done
    property var chosen: ({})                  // id → true
    property var summary: []
    readonly property int chosenCount: Object.keys(chosen).filter(k => chosen[k]).length
    readonly property var musicRoots: library.revision >= 0 ? library.roots.filter(r => r.kind === "music") : []

    title: qsTr("Spotify")
    dialogWidth: 720
    height: Math.min(640, (parent ? parent.height : 640) - 40)

    function toggle(id, on) { const c = Object.assign({}, chosen); c[id] = on; chosen = c }
    function startImport() {
        step = "importing"
        spotify.importPlaylists(Object.keys(chosen).filter(k => chosen[k]))
    }

    onAboutToShow: {
        step = spotify.state === "connected" ? "choose" : "connect"
        if (spotify.state === "connected") spotify.refreshPlaylists()
    }
    Connections {
        target: root.spotify
        function onStateChanged() {
            if (root.spotify.state === "connected" && root.step === "connect") root.step = "choose"
            if (root.spotify.state === "disconnected") root.step = "connect"
        }
        function onPlaylistsChanged() {
            // First time: Liked Songs ticked.
            if (Object.keys(root.chosen).length === 0 && root.spotify.playlists.length > 0) root.toggle("liked", true)
        }
        function onImportFinished(playlists, tracks) {
            root.awaitingMatch = true            // the summary waits for matching to finish
            if (!root.library.matching) root.finishImport()
        }
    }
    property bool awaitingMatch: false
    function finishImport() {
        awaitingMatch = false
        summary = library.spotifyPlaylists().filter(p => chosen[p.id])
        step = "done"
    }
    Connections {
        target: root.library
        function onMatchingChanged() { if (root.awaitingMatch && !root.library.matching) root.finishImport() }
    }

    // ---- Steps indicator
    RowLayout {
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: [{ key: "connect", label: qsTr("1  Connect") }, { key: "choose", label: qsTr("2  Choose") },
                    { key: "music", label: qsTr("3  Your music") }, { key: "importing", label: qsTr("4  Import") }]
            delegate: Rectangle {
                required property var modelData
                required property int index
                readonly property int at: ["connect", "choose", "music", "importing", "done"].indexOf(root.step)
                Layout.fillWidth: true
                implicitHeight: 28
                radius: Theme.radiusSm
                color: index === Math.min(at, 3) ? Theme.accentSoft : Theme.raised
                Label {
                    anchors.centerIn: parent
                    text: modelData.label
                    color: index <= at ? Theme.textStrong : Theme.textMuted
                    font.pixelSize: Theme.fontCaption
                }
            }
        }
    }

    Label {
        Layout.fillWidth: true
        visible: root.spotify.error !== ""
        wrapMode: Text.WordWrap
        text: root.spotify.error
        color: Theme.danger
        font.pixelSize: Theme.fontBody
    }

    // ---- 1 Connect
    ColumnLayout {
        visible: root.step === "connect"
        Layout.fillWidth: true
        spacing: 10
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("VLCx can rebuild your Spotify Liked Songs and playlists from the music files on this computer. It reads your name, your Liked Songs and your playlists, <b>read only</b>, and sends nothing else. You can disconnect at any time.")
            textFormat: Text.StyledText
            color: Theme.text
            font.pixelSize: Theme.fontBody
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: setup.implicitHeight + 24
            radius: Theme.radiusSm
            color: Theme.surface
            border.color: Theme.border
            ColumnLayout {
                id: setup
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                spacing: 8
                Label {
                    text: qsTr("One-time setup: Spotify asks every app to be registered")
                    color: Theme.textStrong
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.Medium
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    textFormat: Text.StyledText
                    linkColor: Theme.accent
                    onLinkActivated: (l) => Qt.openUrlExternally(l)
                    text: qsTr("1. Open the <a href=\"https://developer.spotify.com/dashboard\">Spotify developer dashboard</a> and sign in with your Spotify account.<br>"
                             + "2. Create an app (any name, e.g. “My VLCx”), choose <i>Web API</i>, and add this redirect URI:")
                    color: Theme.text
                    font.pixelSize: Theme.fontBody
                }
                RowLayout {
                    spacing: 8
                    Rectangle {
                        implicitWidth: uri.implicitWidth + 20
                        implicitHeight: 30
                        radius: Theme.radiusSm
                        color: Theme.video
                        Label { id: uri; anchors.centerIn: parent; text: root.spotify.redirectUri; color: Theme.textStrong; font.family: "monospace"; font.pixelSize: Theme.fontBody }
                    }
                    VButton {
                        text: qsTr("Copy")
                        implicitHeight: 30
                        onClicked: { AppUtils.setClipboardText(root.spotify.redirectUri); root.app.act(qsTr("Redirect URI copied"), "") }
                    }
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("3. Copy the app's Client ID and paste it here. (No secret is needed: VLCx signs in with PKCE.)")
                    color: Theme.text
                    font.pixelSize: Theme.fontBody
                }
                VTextField {
                    id: clientField
                    objectName: "spotifyClientId"
                    Layout.fillWidth: true
                    implicitHeight: 32
                    placeholderText: qsTr("Client ID")
                    text: root.spotify.clientId
                    onTextChanged: root.spotify.clientId = text
                }
            }
        }
        Label {
            Layout.fillWidth: true
            visible: root.spotify.state === "waiting"
            wrapMode: Text.WordWrap
            text: qsTr("Your browser is showing Spotify's permission page. Approve VLCx there, then come back here.")
            color: Theme.accent
            font.pixelSize: Theme.fontBody
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("Your sign-in is kept on this computer only (readable just by you). Imported playlists stay in your library even if you disconnect.")
            color: Theme.textMuted
            font.pixelSize: Theme.fontCaption
        }
    }

    // ---- 2 Choose
    ColumnLayout {
        visible: root.step === "choose"
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("Connected as %1. What should VLCx bring over?").arg(root.spotify.userName)
                color: Theme.textStrong
                font.pixelSize: Theme.fontBody
            }
            VButton { text: qsTr("Disconnect"); implicitHeight: 28; onClicked: root.spotify.disconnectAccount() }
        }
        Label {
            visible: root.spotify.busy
            text: root.spotify.status || qsTr("Reading your playlists…")
            color: Theme.textMuted
            font.pixelSize: Theme.fontBody
        }
        ListView {
            id: picks
            objectName: "spotifyPicks"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: root.spotify.playlists
            ScrollBar.vertical: ScrollBar {}
            delegate: AbstractButton {
                id: pick
                required property var modelData
                readonly property bool on: root.chosen[modelData.id] === true
                readonly property bool readable: modelData.readable !== false
                width: ListView.view.width - 12
                height: readable ? 44 : 58
                hoverEnabled: true
                enabled: readable
                ToolTip.visible: hovered && !readable
                ToolTip.text: modelData.why || ""
                onClicked: root.toggle(modelData.id, !on)
                background: Rectangle { radius: Theme.radiusSm; color: pick.on ? Theme.accentSoft : pick.hovered ? Theme.raised : "transparent" }
                contentItem: RowLayout {
                    spacing: 12
                    Rectangle {   // check box
                        Layout.leftMargin: 8
                        width: 18; height: 18; radius: 3
                        color: pick.on ? Theme.accent : "transparent"
                        border.color: pick.on ? Theme.accent : Theme.textMuted
                        Icon { anchors.centerIn: parent; visible: pick.on; name: "check"; size: 14; color: Theme.base }
                    }
                    Icon { name: pick.modelData.id === "liked" ? "heartFilled" : "music"; size: 18; color: pick.modelData.id === "liked" ? Theme.accent : Theme.text }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Label { Layout.fillWidth: true; text: pick.modelData.name; elide: Text.ElideRight; color: pick.readable ? Theme.textStrong : Theme.textMuted; font.pixelSize: Theme.fontBody }
                        Label {
                            Layout.fillWidth: true
                            visible: !pick.readable
                            text: qsTr("Followed, not yours: Spotify doesn't let apps read it. Copy it into a playlist of your own in Spotify to import it.")
                            elide: Text.ElideRight
                            color: Theme.textMuted
                            font.pixelSize: Theme.fontCaption
                        }
                    }
                    Label {
                        text: pick.modelData.count >= 0 ? qsTr("%n song(s)", "", pick.modelData.count) : ""
                        color: Theme.textMuted; font.pixelSize: Theme.fontCaption; Layout.rightMargin: 8
                    }
                }
            }
        }
    }

    // ---- 3 Your music
    ColumnLayout {
        visible: root.step === "music"
        Layout.fillWidth: true
        spacing: 8
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("VLCx looks for each song in your library's music folders, by title, artist and length. Add every folder where you keep music.")
            color: Theme.text
            font.pixelSize: Theme.fontBody
        }
        Repeater {
            model: root.musicRoots
            delegate: RowLayout {
                required property var modelData
                Layout.fillWidth: true
                spacing: 10
                Icon { name: "music"; size: 18; color: Theme.text }
                Label { Layout.fillWidth: true; text: modelData.path; elide: Text.ElideMiddle; color: Theme.textStrong; font.pixelSize: Theme.fontBody }
                Label { text: qsTr("%n item(s)", "", modelData.count); color: Theme.textMuted; font.pixelSize: Theme.fontCaption }
            }
        }
        Label {
            visible: root.musicRoots.length === 0
            text: qsTr("No music folders yet.")
            color: Theme.danger
            font.pixelSize: Theme.fontBody
        }
        RowLayout {
            spacing: 8
            VButton { text: qsTr("Add a music folder…"); onClicked: root.app.addLibraryFolder("music") }
            Label {
                visible: root.library.scanning
                text: qsTr("Reading your music…")
                color: Theme.textMuted
                font.pixelSize: Theme.fontBody
            }
        }
    }

    // ---- 4 Import / done
    ColumnLayout {
        visible: root.step === "importing" || root.step === "done"
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.alignment: Qt.AlignTop
        spacing: 8
        ProgressLine {
            objectName: "importProgress"
            Layout.fillWidth: true
            visible: root.step === "importing"
            text: root.spotify.status || qsTr("Importing…")
            value: root.spotify.progress
        }
        ProgressLine {
            Layout.fillWidth: true
            visible: root.library.matching
            text: qsTr("Matching with your music… %1 %").arg(Math.round(root.library.matchProgress * 100))
            value: root.library.matchProgress
        }
        Label {
            visible: root.step === "done"
            text: qsTr("Imported and matched with your music:")
            color: Theme.textStrong
            font.pixelSize: Theme.fontBody
        }
        Repeater {
            model: root.step === "done" ? root.summary : []
            delegate: RowLayout {
                required property var modelData
                Layout.fillWidth: true
                spacing: 12
                Label { Layout.fillWidth: true; text: modelData.name; elide: Text.ElideRight; color: Theme.textStrong; font.pixelSize: Theme.fontBody }
                Label { text: qsTr("%1 found").arg(modelData.found); color: Theme.text; font.pixelSize: Theme.fontBody }
                Label { visible: modelData.check > 0; text: qsTr("%1 to check").arg(modelData.check); color: Theme.warning; font.pixelSize: Theme.fontBody }
                Label { visible: modelData.missing > 0; text: qsTr("%1 missing").arg(modelData.missing); color: Theme.danger; font.pixelSize: Theme.fontBody }
            }
        }
        // Playlists Spotify wouldn't give (the others were still imported)
        Repeater {
            model: root.step === "done" ? root.spotify.importProblems : []
            delegate: ColumnLayout {
                required property var modelData
                Layout.fillWidth: true
                spacing: 1
                Label { text: qsTr("%1: not imported").arg(modelData.name); color: Theme.danger; font.pixelSize: Theme.fontBody }
                Label { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: modelData.reason; color: Theme.textMuted; font.pixelSize: Theme.fontCaption }
            }
        }
    }

    // Steps without a list keep to the top of the dialog.
    Item { Layout.fillHeight: true; visible: root.step === "connect" || root.step === "music" }

    buttons: [
        VButton {
            visible: root.step === "connect"
            text: root.spotify.state === "waiting" ? qsTr("Cancel") : qsTr("Close")
            onClicked: root.spotify.state === "waiting" ? root.spotify.cancelConnect() : root.close()
        },
        VButton {
            visible: root.step === "connect"
            objectName: "spotifyConnect"
            primary: true
            enabled: root.spotify.clientId.length > 0 && root.spotify.state !== "waiting"
            text: qsTr("Connect to Spotify")
            onClicked: root.spotify.connectAccount()
        },
        VButton { visible: root.step === "music"; text: qsTr("Back"); onClicked: root.step = "choose" },
        VButton {
            visible: root.step === "choose"
            objectName: "spotifyNext"
            primary: true
            enabled: root.chosenCount > 0
            text: qsTr("Next: your music")
            onClicked: root.step = "music"
        },
        VButton {
            visible: root.step === "music"
            objectName: "spotifyImport"
            primary: true
            enabled: !root.library.scanning
            text: qsTr("Import %n playlist(s)", "", root.chosenCount)
            onClicked: root.startImport()
        },
        VButton {
            visible: root.step === "done"
            objectName: "spotifyOpen"
            primary: true
            text: qsTr("Open playlists")
            onClicked: { root.close(); root.app.openLibrary("music:playlists") }
        }
    ]
}
