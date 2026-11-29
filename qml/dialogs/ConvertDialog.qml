import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import VLCx

// Convert / save and Stream to network (brief §7): two focused modes of one dialog.
// The job runs in MediaConverter (its own libVLC instance), so closing the dialog doesn't stop it.
VDialog {
    id: root

    required property VlcPlayer player
    required property MediaConverter converter
    property string mode: "convert"          // "convert" | "stream"
    property url source: ""

    readonly property bool busy: converter.running && converter.mode === mode
    readonly property var profiles: converter.profiles()

    title: mode === "convert" ? qsTr("Convert / save") : qsTr("Stream to network")
    dialogWidth: 540

    onAboutToShow: {
        destField.cursorPosition = 0
        if (!converter.running)
            source = player.currentUrl
        if (mode === "convert" && destField.text.length === 0 && source.toString().length > 0)
            destField.text = AppUtils.localPath(AppUtils.suggestedOutput(source, converter.extensionFor(profiles[profileBox.currentIndex].id)))
    }

    function start() {
        if (mode === "convert") {
            converter.startConvert(source, profiles[profileBox.currentIndex].id, AppUtils.localFileUrl(destField.text))
        } else {
            converter.startStream(source, parseInt(portField.text), transcode.checked, AppUtils.lanAddress())
        }
    }

    FileDialog {
        id: sourceDialog
        title: qsTr("Choose media")
        fileMode: FileDialog.OpenFile
        onAccepted: {
            root.source = selectedFile
            if (root.mode === "convert")
                destField.text = AppUtils.localPath(AppUtils.suggestedOutput(selectedFile, root.converter.extensionFor(root.profiles[profileBox.currentIndex].id)))
        }
    }
    FileDialog {
        id: destDialog
        title: qsTr("Save as")
        fileMode: FileDialog.SaveFile
        onAccepted: destField.text = AppUtils.localPath(selectedFile)
    }

    // --- Source
    Label { text: qsTr("Source"); color: Theme.text; font.pixelSize: Theme.fontBody }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        VTextField {
            Layout.fillWidth: true
            readOnly: true
            text: root.source.toString().length > 0 ? AppUtils.fileName(root.source) : ""
            placeholderText: qsTr("Nothing selected")
        }
        VButton { text: qsTr("Browse…"); enabled: !root.busy; onClicked: sourceDialog.open() }
    }

    // --- Convert options
    ColumnLayout {
        Layout.fillWidth: true
        visible: root.mode === "convert"
        spacing: 12
        Label { text: qsTr("Format"); color: Theme.text; font.pixelSize: Theme.fontBody }
        VComboBox {
            id: profileBox
            Layout.fillWidth: true
            model: root.profiles
            textRole: "name"
            enabled: !root.busy
            onActivated: {
                // Keep the destination's extension in step with the format.
                const ext = root.converter.extensionFor(root.profiles[currentIndex].id)
                if (destField.text.length > 0)
                    destField.text = destField.text.replace(/\.[^./]+$/, "") + "." + ext
            }
        }
        Label { text: qsTr("Save to"); color: Theme.text; font.pixelSize: Theme.fontBody }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            VTextField { id: destField; Layout.fillWidth: true; enabled: !root.busy; placeholderText: qsTr("File name") }
            VButton { text: qsTr("Browse…"); enabled: !root.busy; onClicked: destDialog.open() }
        }
    }

    // --- Stream options
    ColumnLayout {
        Layout.fillWidth: true
        visible: root.mode === "stream"
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            Label { Layout.fillWidth: true; text: qsTr("Port"); color: Theme.text; font.pixelSize: Theme.fontBody }
            VTextField {
                id: portField
                implicitWidth: 100
                text: "8080"
                enabled: !root.busy
                validator: IntValidator { bottom: 1024; top: 65535 }
                inputMethodHints: Qt.ImhDigitsOnly
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("Re-encode to H.264 + AAC so any device can play it")
                color: Theme.text
                font.pixelSize: Theme.fontBody
            }
            VToggle { id: transcode; checked: true; enabled: !root.busy }
        }
    }

    // --- Progress and results
    ProgressBar {
        id: progress
        Layout.fillWidth: true
        visible: root.mode === "convert" && (root.busy || (root.converter.mode === "convert" && root.converter.progress > 0))
        value: root.converter.progress
        background: Rectangle { implicitHeight: 10; radius: Theme.radiusSm; color: Theme.video }
        contentItem: Item {
            Rectangle {
                width: progress.visualPosition * parent.width
                height: parent.height
                radius: Theme.radiusSm
                color: Theme.accent
            }
        }
    }
    Label {
        Layout.fillWidth: true
        wrapMode: Text.WrapAnywhere
        visible: text.length > 0
        color: root.converter.errorString.length > 0 ? Theme.accent : Theme.text
        font.pixelSize: Theme.fontBody
        text: {
            if (root.converter.errorString.length > 0)
                return root.converter.errorString
            if (root.converter.mode !== root.mode)
                return ""
            if (root.mode === "stream" && root.busy)
                return qsTr("Streaming. Open this address on another device (VLC, a browser or a TV app):\n%1").arg(root.converter.output)
            if (root.mode === "convert" && root.busy)
                return qsTr("Converting… %1 %").arg(Math.round(root.converter.progress * 100))
            if (root.mode === "convert" && root.converter.progress >= 1)
                return qsTr("Saved to %1").arg(root.converter.output)
            return ""
        }
    }

    buttons: [
        VButton { text: root.busy ? qsTr("Hide") : qsTr("Close"); onClicked: root.close() },
        VButton {
            visible: root.mode === "convert" && !root.busy && root.converter.mode === "convert" && root.converter.progress >= 1
            text: qsTr("Play result")
            onClicked: { root.player.openUrls([AppUtils.localFileUrl(root.converter.output)]); root.close() }
        },
        VButton {
            text: root.busy ? (root.mode === "convert" ? qsTr("Cancel") : qsTr("Stop streaming"))
                            : (root.mode === "convert" ? qsTr("Start") : qsTr("Start streaming"))
            primary: !root.busy
            enabled: root.busy || (root.source.toString().length > 0 && !root.converter.running
                                   && (root.mode === "stream" || destField.text.length > 0))
            onClicked: root.busy ? root.converter.stop() : root.start()
        }
    ]
}
