import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// A titled block of the sidebar ("Defaults", "Synchronization", "Appearance" in "Subtitles.png"),
// separated from the next one by a hairline.
ColumnLayout {
    id: root

    property string title: ""
    property string note: ""          // small muted line under the title
    default property alias content: body.data
    property bool divider: true

    Layout.fillWidth: true
    spacing: 0

    Label {
        Layout.topMargin: 18
        Layout.leftMargin: 16
        text: root.title
        color: Theme.textStrong
        font.pixelSize: Theme.fontHeader
        font.weight: Font.Medium
    }
    Label {
        Layout.leftMargin: 16
        Layout.rightMargin: 16
        Layout.topMargin: 2
        Layout.fillWidth: true
        visible: root.note.length > 0
        text: root.note
        wrapMode: Text.WordWrap
        color: Theme.textMuted
        font.pixelSize: Theme.fontCaption
    }
    ColumnLayout {
        id: body
        Layout.fillWidth: true
        Layout.leftMargin: 16
        Layout.rightMargin: 16
        Layout.topMargin: 12
        Layout.bottomMargin: 18
        spacing: 12
    }
    Rectangle {
        Layout.fillWidth: true
        visible: root.divider
        implicitHeight: 1
        color: Theme.border
    }
}
