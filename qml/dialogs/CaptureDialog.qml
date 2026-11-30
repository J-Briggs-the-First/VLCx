import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Open capture device (brief §7): webcams and capture cards (Video4Linux on Linux, DirectShow on Windows).
VDialog {
    id: root

    required property VlcPlayer player
    property var devices: []

    title: qsTr("Open capture device")

    onAboutToShow: devices = AppUtils.captureDevices()

    function go() {
        if (devices.length === 0) return
        const dev = devices[deviceBox.currentIndex]
        // Sound, when asked: Linux adds the default PulseAudio/PipeWire input; on Windows the camera brings its own.
        player.openWithOptions(dev.mrl, dev.name, withSound.checked && dev.soundOption ? [dev.soundOption] : [])
        close()
    }

    Label { text: qsTr("Video device"); color: Theme.text; font.pixelSize: Theme.fontBody }
    VComboBox {
        id: deviceBox
        Layout.fillWidth: true
        model: root.devices
        textRole: "name"
        enabled: root.devices.length > 0
        displayText: root.devices.length > 0 ? currentText : qsTr("No camera or capture card found")
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 4
        Label {
            Layout.fillWidth: true
            text: qsTr("Include sound from the default microphone")
            color: Theme.text
            font.pixelSize: Theme.fontBody
        }
        VToggle { id: withSound }
    }

    buttons: [
        VButton { text: qsTr("Cancel"); onClicked: root.close() },
        VButton { text: qsTr("Play"); primary: true; enabled: root.devices.length > 0; onClicked: root.go() }
    ]
}
