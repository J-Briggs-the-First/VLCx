import QtQuick
import QtQuick.Controls
import VLCx

// The single "⋯" menu that replaces VLC's top menu bar (brief §3): opening media plus app-level
// entries. Playback options live in the right-click menu instead of being repeated here.
OpenMediaMenu {
    id: root

    menuWidth: 270

    VMenuSeparator {}
    VMenuItem { text: qsTr("Keyboard shortcuts (coming soon)"); iconName: "keyboard"; enabled: false }
    VMenuItem { text: qsTr("Settings (coming soon)"); iconName: "settings"; keyText: "Ctrl+P"; enabled: false }
    VMenuItem { text: qsTr("About VLCx"); iconName: "info"; onTriggered: root.app.showAbout() }
    VMenuSeparator {}
    VMenuItem { text: qsTr("Quit"); iconName: "quit"; keyText: "Ctrl+Q"; onTriggered: Qt.quit() }
}
