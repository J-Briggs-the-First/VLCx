import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// One selectable row in the track popup: [✓] Primary  secondary
AbstractButton {
    id: root

    property string primary: ""
    property string secondary: ""
    property bool selected: false
    property string leadingIcon: "check"   // shown only when selected, unless alwaysShowIcon
    property bool alwaysShowIcon: false

    implicitHeight: 32
    Layout.fillWidth: true
    focusPolicy: Qt.NoFocus
    hoverEnabled: true

    Accessible.role: Accessible.RadioButton
    Accessible.name: primary + (secondary ? ", " + secondary : "")
    Accessible.checked: selected

    background: Rectangle {
        radius: Theme.radiusSm
        color: root.pressed ? Theme.track : (root.hovered ? Theme.raised : "transparent")
    }

    contentItem: RowLayout {
        spacing: 10
        Item {
            Layout.leftMargin: 6
            implicitWidth: 16
            implicitHeight: 16
            Icon {
                anchors.centerIn: parent
                visible: root.selected || root.alwaysShowIcon
                name: root.leadingIcon
                size: 16
                color: root.selected ? Theme.accent : Theme.text
            }
        }
        Label {
            Layout.fillWidth: true
            text: root.primary
            elide: Text.ElideRight
            textFormat: Text.PlainText
            color: root.selected ? Theme.textStrong : Theme.text
            font.pixelSize: Theme.fontBody
        }
        Label {
            Layout.rightMargin: 8
            visible: text.length > 0
            text: root.secondary
            elide: Text.ElideRight
            textFormat: Text.PlainText
            color: Theme.textMuted
            font.pixelSize: Theme.fontCaption
        }
    }
}
