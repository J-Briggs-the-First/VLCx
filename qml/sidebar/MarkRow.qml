import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// One chapter or bookmark in Sidebar → Playback: [icon] 00:12:34  Name   [✎][✕]
// Click jumps there. Bookmarks can be renamed in place (Enter keeps, Esc cancels) and removed.
Rectangle {
    id: root

    property string iconName: "bookmark"
    property real time: 0
    property string name: ""
    property bool current: false
    property bool editable: false
    property var formatter: (ms) => ""
    property bool editing: false
    signal jump()
    signal renamed(string text)
    signal removed()

    Layout.fillWidth: true
    implicitHeight: 32
    radius: Theme.radiusSm
    color: current ? Theme.accentSoft : (rowHover.hovered ? Theme.raised : "transparent")

    HoverHandler { id: rowHover }
    TapHandler { enabled: !root.editing; onTapped: root.jump() }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 4
        spacing: 8
        Icon { name: root.iconName; size: 15; color: root.current ? Theme.accent : Theme.textMuted }
        Label {
            text: root.formatter(root.time)
            color: root.current ? Theme.accent : Theme.textMuted
            font.pixelSize: Theme.fontCaption
            Layout.preferredWidth: 58
        }
        Label {
            visible: !root.editing
            Layout.fillWidth: true
            text: root.name
            elide: Text.ElideRight
            color: root.current ? Theme.textStrong : Theme.text
            font.pixelSize: Theme.fontBody
        }
        VTextField {
            id: field
            visible: root.editing
            Layout.fillWidth: true
            implicitHeight: 26
            text: root.name
            Keys.onEscapePressed: root.editing = false
            onAccepted: { root.renamed(text); root.editing = false }
            onActiveFocusChanged: if (!activeFocus && root.editing) { root.renamed(text); root.editing = false }
        }
        IconButton {
            visible: root.editable && (rowHover.hovered || root.editing)
            iconName: "edit"
            tip: qsTr("Rename")
            onClicked: { root.editing = true; field.text = root.name; field.forceActiveFocus(); field.selectAll() }
        }
        IconButton {
            visible: root.editable && rowHover.hovered && !root.editing
            iconName: "close"
            tip: qsTr("Remove this bookmark")
            onClicked: root.removed()
        }
    }
}
