import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Dialog shell in the settings-window style: dark panel, title + close button, content, button row.
// Content goes in the default property; buttons go in `buttons`.
Dialog {
    id: root

    default property alias content: body.data
    property alias buttons: buttonRow.data
    property int dialogWidth: 480

    modal: true
    focus: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(dialogWidth, (parent ? parent.width : dialogWidth) - 32)
    padding: 20
    topPadding: 8
    closePolicy: Popup.CloseOnEscape

    Overlay.modal: Rectangle { color: "#99000000" }

    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fadeIn } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.fadeIn } }

    background: Rectangle {
        color: Theme.base
        radius: Theme.radiusLg
        border.color: Theme.border
    }

    header: RowLayout {
        spacing: 8
        Label {
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.topMargin: 16
            text: root.title
            color: Theme.textStrong
            font.pixelSize: Theme.fontTitle - 2
            elide: Text.ElideRight
        }
        IconButton {
            Layout.rightMargin: 12
            Layout.topMargin: 12
            iconName: "close"
            tip: qsTr("Close") + "  ·  Esc"
            onClicked: root.close()
        }
    }

    contentItem: ColumnLayout {
        id: body
        spacing: 12
    }

    footer: RowLayout {
        spacing: 0
        Item { Layout.fillWidth: true }
        RowLayout {
            id: buttonRow
            Layout.rightMargin: 20
            Layout.bottomMargin: 20
            spacing: 8
        }
    }
}
