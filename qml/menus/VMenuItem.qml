import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// [two-tone icon]  Label ............ Shortcut / ›
// `selected` shows an accent tick in the icon slot (radio-style lists: tracks, speeds, ratios).
MenuItem {
    id: root

    property string iconName: subMenu && subMenu.iconName !== undefined ? subMenu.iconName : ""
    property string keyText: ""
    property bool selected: false

    implicitWidth: Math.max(220, row.implicitWidth + leftPadding + rightPadding)
    implicitHeight: 32
    leftPadding: 8
    rightPadding: 8
    focusPolicy: Qt.NoFocus
    opacity: enabled ? 1.0 : 0.4

    arrow: Item {}
    indicator: Item {}

    background: Rectangle {
        radius: Theme.radiusSm
        color: root.highlighted ? Theme.raised : "transparent"
    }

    contentItem: RowLayout {
        id: row
        spacing: 12

        Item {
            implicitWidth: 18
            implicitHeight: 18
            Icon {
                anchors.centerIn: parent
                visible: root.selected || root.iconName.length > 0
                name: root.selected ? "check" : root.iconName
                size: 18
                color: root.selected ? Theme.accent : Theme.text
                accentColor: Theme.accent
            }
        }

        Label {
            Layout.fillWidth: true
            text: root.text
            elide: Text.ElideRight
            textFormat: Text.PlainText
            color: root.highlighted || root.selected ? Theme.textStrong : Theme.text
            font.pixelSize: Theme.fontBody
        }

        Label {
            visible: !root.subMenu && root.keyText.length > 0
            text: root.keyText
            color: Theme.textMuted
            font.pixelSize: Theme.fontBody
        }

        Icon {
            visible: !!root.subMenu
            name: "chevron"
            size: 14
            color: Theme.textMuted
        }
    }
}
