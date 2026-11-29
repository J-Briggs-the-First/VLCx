import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Rename something (a playlist): one field, Enter or Rename to keep, Esc to cancel. `hint` explains
// what an empty name does (e.g. "Leave empty for Spotify's name").
VDialog {
    id: root

    property string name: ""
    property string hint: ""
    property bool allowEmpty: false
    signal renamed(string name)

    title: qsTr("Rename")
    dialogWidth: 420
    onAboutToShow: { field.text = name; field.forceActiveFocus(); field.selectAll() }

    function accept() {
        const n = field.text.trim()
        if (n.length === 0 && !allowEmpty) return
        root.renamed(n)
        close()
    }

    VTextField {
        id: field
        objectName: "renameField"
        Layout.fillWidth: true
        implicitHeight: 34
        onAccepted: root.accept()
    }
    Label {
        Layout.fillWidth: true
        visible: root.hint !== ""
        wrapMode: Text.WordWrap
        text: root.hint
        color: Theme.textMuted
        font.pixelSize: Theme.fontCaption
    }

    buttons: [
        VButton { text: qsTr("Cancel"); onClicked: root.close() },
        VButton { text: qsTr("Rename"); primary: true; onClicked: root.accept() }
    ]
}
