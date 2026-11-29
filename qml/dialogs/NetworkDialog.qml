import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Open network stream (brief §7). An M3U/M3U8 playlist URL becomes a queue of its entries (brief §6).
VDialog {
    id: root

    required property VlcPlayer player

    readonly property url parsed: AppUtils.mediaUrlFromText(urlField.text)
    readonly property bool valid: parsed.toString().length > 0

    title: qsTr("Open network stream")

    onAboutToShow: {
        // Prefill from the clipboard when it holds a URL, like VLC.
        const clip = AppUtils.mediaUrlFromText(AppUtils.clipboardText())
        urlField.text = clip.toString().length > 0 && !clip.toString().startsWith("file:") ? clip.toString() : ""
        urlField.forceActiveFocus()
        urlField.selectAll()
    }

    function go(enqueueOnly) {
        if (!valid) return
        if (enqueueOnly) player.enqueue([parsed]); else player.openUrls([parsed])
        close()
    }

    Label {
        text: qsTr("Address")
        color: Theme.text
        font.pixelSize: Theme.fontBody
    }
    VTextField {
        id: urlField
        Layout.fillWidth: true
        placeholderText: "https://…   rtsp://…   udp://@:1234"
        onAccepted: root.go(false)
    }
    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: urlField.text.length > 0 && !root.valid
            ? qsTr("That doesn't look like an address. Include the scheme, for example https://")
            : qsTr("Works with web streams (HTTP, HLS, DASH), RTSP, RTP/UDP, SMB and FTP. Paste a playlist link (.m3u) to load every channel in it.")
        color: urlField.text.length > 0 && !root.valid ? Theme.accent : Theme.textMuted
        font.pixelSize: Theme.fontCaption
    }

    buttons: [
        VButton { text: qsTr("Cancel"); onClicked: root.close() },
        VButton { text: qsTr("Add to queue"); enabled: root.valid && root.player.hasMedia; onClicked: root.go(true) },
        VButton { text: qsTr("Play"); primary: true; enabled: root.valid; onClicked: root.go(false) }
    ]
}
