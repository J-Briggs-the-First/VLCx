import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// About: version, credits and the attribution the design licence requires (guardrails/07).
VDialog {
    id: root

    title: qsTr("About VLCx")
    dialogWidth: 460

    RowLayout {
        spacing: 14
        Image {
            source: "qrc:/qt/qml/VLCx/resources/branding/vlcx-256.png"
            sourceSize: Qt.size(256, 256)
            Layout.preferredWidth: 64
            Layout.preferredHeight: 64
            smooth: true
            mipmap: true
        }
        ColumnLayout {
            spacing: 2
            Label {
                text: "VLCx " + AppUtils.version()
                color: Theme.textStrong
                font.pixelSize: Theme.fontHeader
            }
            Label {
                text: qsTr("A modern interface for the VLC engine")
                color: Theme.textMuted
                font.pixelSize: Theme.fontBody
            }
        }
    }
    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        textFormat: Text.StyledText
        linkColor: Theme.accent
        color: Theme.text
        font.pixelSize: Theme.fontBody
        onLinkActivated: (link) => Qt.openUrlExternally(link)
        text: qsTr("Design adapted from <a href=\"https://www.figma.com/community/file/1691465999134370980\">VLC Redesign</a> by Juxtopposed, licensed <a href=\"https://creativecommons.org/licenses/by/4.0/\">CC BY 4.0</a>.") + "<br>"
            + qsTr("Playback by <a href=\"https://www.videolan.org/vlc/libvlc.html\">libVLC</a> (LGPL-2.1-or-later). Interface built with Qt (LGPL-3.0).") + "<br><br>"
            + qsTr("VLCx is an independent project and is not affiliated with or endorsed by VideoLAN. “VLC” and the traffic cone are VideoLAN trademarks; VLCx's cone is its own drawing, a nod to VLC.")
    }

    buttons: [
        VButton { text: qsTr("Close"); primary: true; onClicked: root.close() }
    ]
}
