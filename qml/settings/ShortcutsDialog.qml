import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Keyboard shortcuts (brief §9: hotkeys in their own dialog, with a direct menu entry; F1).
// Every action, grouped and searchable. Click a key to change it: press the new keys (Esc cancels,
// Backspace removes the shortcut). A key already in use is reported, and can be taken over.
VDialog {
    id: root

    property string filter: ""
    property string capturing: ""        // action id waiting for a key press
    property string pendingKey: ""       // captured key that is already used
    property string conflictWith: ""
    readonly property var all: { revision; return Hotkeys.actions() }   // revision: re-read after changes
    property int revision: 0
    readonly property var shown: filter.length === 0 ? all
        : all.filter(a => (a.label + " " + a.group + " " + a.display).toLowerCase().includes(filter.toLowerCase()))

    function labelOf(id) { return (all.find(a => a.id === id) || {}).label || id }
    function begin(id) { capturing = id; pendingKey = ""; conflictWith = ""; catcher.forceActiveFocus() }
    function finish() { capturing = ""; pendingKey = ""; conflictWith = ""; revision++ }

    title: qsTr("Keyboard shortcuts")
    dialogWidth: 760
    height: Math.min(720, (parent ? parent.height : 720) - 40)
    onAboutToShow: { filter = ""; searchField.text = ""; finish() }
    Connections { target: Hotkeys; function onChanged() { root.revision++ } }

    // Catches the next key press while changing a shortcut (before any window shortcut sees it).
    Item {
        id: catcher
        width: 0; height: 0
        focus: root.capturing.length > 0
        Keys.onShortcutOverride: (e) => e.accepted = root.capturing.length > 0
        Keys.onPressed: (e) => {
            if (root.capturing.length === 0) return
            e.accepted = true
            if (e.key === Qt.Key_Escape) { root.finish(); return }
            if (e.key === Qt.Key_Backspace || e.key === Qt.Key_Delete) { Hotkeys.assign(root.capturing, ""); root.finish(); return }
            const seq = Hotkeys.sequenceFor(e.key, e.modifiers)
            if (seq.length === 0) return                       // a modifier on its own: keep waiting
            const clash = Hotkeys.trySet(root.capturing, seq)
            if (clash.length === 0) { root.finish(); return }
            root.pendingKey = seq
            root.conflictWith = clash
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        VTextField {
            id: searchField
            Layout.fillWidth: true
            leftPadding: 34
            placeholderText: qsTr("Search actions or keys")
            onTextChanged: root.filter = text.trim()
            Icon { anchors.verticalCenter: parent.verticalCenter; x: 10; name: "search"; size: 15; color: Theme.textMuted }
        }
        Label {
            text: qsTr("Defaults are VLC's keys")
            color: Theme.textMuted
            font.pixelSize: Theme.fontCaption
        }
    }

    // Conflict bar
    Rectangle {
        Layout.fillWidth: true
        visible: root.conflictWith.length > 0
        implicitHeight: conflictRow.implicitHeight + 16
        radius: Theme.radiusSm
        color: Theme.accentSoft
        RowLayout {
            id: conflictRow
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 10 }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("%1 is already used by “%2”.").arg(Hotkeys.display(root.pendingKey)).arg(root.labelOf(root.conflictWith))
                color: Theme.textStrong
                font.pixelSize: Theme.fontBody
            }
            VButton { text: qsTr("Use it here instead"); primary: true
                      onClicked: { Hotkeys.assign(root.capturing, root.pendingKey); root.finish() } }
            VButton { text: qsTr("Cancel"); onClicked: root.finish() }
        }
    }

    ListView {
        id: list
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredHeight: 460
        clip: true
        model: root.shown
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        section.property: "group"
        section.delegate: Label {
            required property string section
            topPadding: 14
            bottomPadding: 4
            text: section
            color: Theme.textStrong
            font.pixelSize: Theme.fontHeader
            font.weight: Font.Medium
        }
        delegate: RowLayout {
            id: row
            required property var modelData
            width: ListView.view.width - 14
            height: 38
            spacing: 10
            Label {
                Layout.fillWidth: true
                text: row.modelData.label
                color: Theme.text
                font.pixelSize: Theme.fontBody
            }
            AbstractButton {
                id: keyButton
                readonly property bool waiting: root.capturing === row.modelData.id
                implicitWidth: Math.max(120, keyText.implicitWidth + 24)
                implicitHeight: 30
                hoverEnabled: true
                focusPolicy: Qt.TabFocus
                Accessible.name: qsTr("Change the shortcut for %1").arg(row.modelData.label)
                onClicked: root.begin(row.modelData.id)
                background: Rectangle {
                    radius: Theme.radiusSm
                    color: keyButton.waiting ? Theme.accentSoft : (keyButton.hovered ? Theme.raised : Theme.video)
                    border.width: keyButton.waiting || keyButton.visualFocus ? 1 : 0
                    border.color: Theme.accent
                }
                contentItem: Label {
                    id: keyText
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    text: keyButton.waiting ? qsTr("Press keys…") : (row.modelData.display || qsTr("None"))
                    color: keyButton.waiting ? Theme.accent : (row.modelData.display ? Theme.textStrong : Theme.textMuted)
                    font.pixelSize: Theme.fontBody
                }
            }
            IconButton {
                iconName: "recent"
                tip: qsTr("Back to VLC's key (%1)").arg(Hotkeys.display(row.modelData.defaultKey))
                opacity: row.modelData.isDefault ? 0 : 1
                enabled: !row.modelData.isDefault
                onClicked: Hotkeys.reset(row.modelData.id)
            }
        }
    }

    Label {
        Layout.fillWidth: true
        text: root.capturing.length > 0 ? qsTr("Press the new keys. Esc cancels; Backspace removes the shortcut.")
                                        : qsTr("Click a key to change it.")
        color: Theme.textMuted
        font.pixelSize: Theme.fontCaption
    }

    buttons: [
        VButton { text: qsTr("Reset all to VLC's keys"); onClicked: Hotkeys.resetAll() },
        VButton { text: qsTr("Done"); primary: true; onClicked: root.close() }
    ]
}
