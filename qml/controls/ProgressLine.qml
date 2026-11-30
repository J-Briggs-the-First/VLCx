import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// A thin progress line with a caption, for long background work (reading a big playlist, matching it
// with your music). value 0…1; a negative value shows a sweeping bar (not known yet).
ColumnLayout {
    id: root

    property string text: ""
    property real value: -1

    spacing: 4
    Label {
        Layout.fillWidth: true
        visible: root.text !== ""
        text: root.text
        elide: Text.ElideRight
        color: Theme.accent
        font.pixelSize: Theme.fontCaption
    }
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: 4
        radius: 2
        color: Theme.track
        clip: true
        Rectangle {
            visible: root.value >= 0
            width: parent.width * Math.max(0, Math.min(1, root.value))
            height: parent.height
            radius: 2
            color: Theme.accent
            Behavior on width { NumberAnimation { duration: 150 } }
        }
        Rectangle {   // not known yet: a sweeping segment
            id: sweep
            visible: root.value < 0
            width: parent.width * 0.3
            height: parent.height
            radius: 2
            color: Theme.accent
            NumberAnimation on x {
                running: sweep.visible
                loops: Animation.Infinite
                from: -sweep.width
                to: sweep.parent.width
                duration: 1100
            }
        }
    }
}
