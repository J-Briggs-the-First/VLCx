import QtQuick
import QtQuick.Controls
import VLCx

// Dropdown from the Figma settings frames ("English ⌄").
ComboBox {
    id: root

    implicitHeight: 34
    leftPadding: 12
    rightPadding: 36
    font.pixelSize: Theme.fontBody
    hoverEnabled: true

    contentItem: Label {
        text: root.displayText
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        color: Theme.textStrong
        font: root.font
    }

    indicator: Icon {
        x: root.width - width - 12
        y: (root.height - height) / 2
        name: "chevron"
        size: 14
        rotation: 90
        color: Theme.text
    }

    background: Rectangle {
        implicitWidth: 240
        radius: Theme.radiusSm
        color: root.hovered ? Theme.raised : Qt.darker(Theme.raised, 1.15)
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.accent
    }

    delegate: ItemDelegate {
        id: option
        required property var modelData
        required property int index
        width: ListView.view ? ListView.view.width : implicitWidth
        height: 32
        highlighted: root.highlightedIndex === index
        contentItem: Label {
            text: root.textRole && typeof option.modelData === "object" ? option.modelData[root.textRole] : option.modelData
            color: root.currentIndex === option.index ? Theme.accent : Theme.textStrong
            font.pixelSize: Theme.fontBody
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: Theme.radiusSm
            color: option.highlighted ? Theme.raised : "transparent"
        }
    }

    popup: Popup {
        y: root.height + 4
        width: root.width
        padding: 4
        implicitHeight: Math.min(contentItem.implicitHeight + 8, 300)
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: root.popup.visible ? root.delegateModel : null
            currentIndex: root.highlightedIndex
        }
        background: Rectangle {
            color: Theme.surface
            radius: Theme.radiusMd
            border.color: Theme.border
        }
    }
}
