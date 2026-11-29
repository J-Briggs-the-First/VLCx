import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// "Continue from 12:34?" (brief §6): right above the play button, where the eyes already are, not in
// a far corner, and it waits 15 seconds (the video's complaint was 5 seconds, too far away).
Rectangle {
    id: root

    property real position: 0         // ms
    property string timeText: ""
    signal resume()
    signal dismissed()

    function show(ms, text) {
        position = ms
        timeText = text
        visible = true
        countdown.restart()
    }
    function hide() {
        visible = false
        countdown.stop()
    }

    visible: false
    width: row.implicitWidth + 24
    height: 44
    radius: Theme.radiusMd
    color: Theme.surface
    border.color: Theme.border

    NumberAnimation {
        id: countdown
        target: bar
        property: "width"
        from: root.width - 8
        to: 0
        duration: 15000
        onFinished: { root.hide(); root.dismissed() }
    }

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 10
        Label {
            text: qsTr("Continue from %1?").arg(root.timeText)
            color: Theme.textStrong
            font.pixelSize: Theme.fontBody
        }
        VButton { text: qsTr("Resume"); primary: true; implicitHeight: 28; onClicked: { root.hide(); root.resume() } }
        VButton { text: qsTr("Start over"); implicitHeight: 28; onClicked: { root.hide(); root.dismissed() } }
    }

    Rectangle { // time left to answer
        id: bar
        x: 4
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 2
        height: 2
        radius: 1
        color: Theme.accent
        opacity: 0.6
    }
}
