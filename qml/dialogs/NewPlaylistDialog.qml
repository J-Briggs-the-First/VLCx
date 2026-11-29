import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// "New playlist": a name, then the chosen items (if any) go in (brief §6: "write a name for your
// playlist and select your files").
VDialog {
    id: root

    required property Library library
    property var urls: []
    signal created(int id, string name)

    title: qsTr("New playlist")
    dialogWidth: 420
    onAboutToShow: { nameField.text = ""; nameField.forceActiveFocus() }

    function create() {
        const name = nameField.text.trim()
        if (name.length === 0) return
        const id = library.createPlaylist(name, urls)
        if (id >= 0) root.created(id, name)
        close()
    }

    Label { text: qsTr("Name"); color: Theme.text; font.pixelSize: Theme.fontBody }
    VTextField { id: nameField; Layout.fillWidth: true; placeholderText: qsTr("e.g. Weekend films"); onAccepted: root.create() }
    Label {
        visible: root.urls.length > 0
        text: qsTr("%n item(s) will be added", "", root.urls.length)
        color: Theme.textMuted
        font.pixelSize: Theme.fontCaption
    }

    buttons: [
        VButton { text: qsTr("Cancel"); onClicked: root.close() },
        VButton { text: qsTr("Create"); primary: true; enabled: nameField.text.trim().length > 0; onClicked: root.create() }
    ]
}
