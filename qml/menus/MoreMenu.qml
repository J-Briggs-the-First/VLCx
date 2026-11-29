import QtQuick
import QtQuick.Controls
import VLCx

// The single "⋯" menu that replaces VLC's top menu bar (brief §3): opening media plus app-level
// entries. Playback options live in the right-click menu instead of being repeated here.
OpenMediaMenu {
    id: root

    menuWidth: 270

    VMenuSeparator {}
    VMenuItem { text: qsTr("Keyboard shortcuts"); iconName: "keyboard"; keyText: Hotkeys.labels.shortcuts; onTriggered: root.app.openShortcuts() }
    VMenuItem { text: qsTr("Settings"); iconName: "settings"; keyText: Hotkeys.labels.settings; onTriggered: root.app.openSettings("") }
    VMenuItem { text: qsTr("About VLCx"); iconName: "info"; onTriggered: root.app.showAbout() }
    VMenuSeparator {}
    VMenuItem { text: qsTr("Quit"); iconName: "quit"; keyText: Hotkeys.labels.quit; onTriggered: Qt.quit() }
}
