import QtQuick
import QtQuick.Controls
import VLCx

// "Open media" (brief §7): the old all-in-one dialog split into focused entries, with VLC's shortcuts.
// Used as a sub-menu of the right-click menu and as the top of the "⋯" menu.
VMenu {
    id: root

    required property var app
    required property VlcPlayer player

    title: qsTr("Open media")
    iconName: "open"

    VMenuItem { text: qsTr("Open file…"); iconName: "file"; keyText: "Ctrl+O"; onTriggered: root.app.openFile() }
    VMenuItem { text: qsTr("Open folder…"); iconName: "open"; keyText: "Ctrl+F"; onTriggered: root.app.openFolder() }
    VMenuItem { text: qsTr("Network stream…"); iconName: "network"; keyText: "Ctrl+N"; onTriggered: root.app.openNetwork() }
    VMenuItem { text: qsTr("Capture device…"); iconName: "capture"; keyText: "Ctrl+C"; onTriggered: root.app.openCapture() }
    VMenuItem { text: qsTr("Open from clipboard"); iconName: "clipboard"; keyText: "Ctrl+V"; onTriggered: root.app.openClipboard() }

    ChoiceMenu {
        title: qsTr("Recent media")
        iconName: "recent"
        model: root.player.recentMedia
        valueRole: "url"
        emptyText: qsTr("Nothing yet")
        onChosen: (url) => root.player.openUrls([url])
        VMenuSeparator { visible: root.player.recentMedia.length > 0 }
        VMenuItem {
            text: qsTr("Clear recent media")
            iconName: "close"
            enabled: root.player.recentMedia.length > 0
            onTriggered: root.player.clearRecent()
        }
    }

    VMenuSeparator {}
    VMenuItem { text: qsTr("Convert / save…"); iconName: "convert"; keyText: "Ctrl+R"; onTriggered: root.app.openConvert() }
    VMenuItem { text: qsTr("Stream to network…"); iconName: "stream"; keyText: "Ctrl+S"; onTriggered: root.app.openStream() }
}
