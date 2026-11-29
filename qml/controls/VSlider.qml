import QtQuick
import QtQuick.Controls
import VLCx

// Thick slider from "Subtitles.png" / "Property 1=expanded-3.png": dark well, soft-accent fill from
// `origin` to the handle, and an accent bar handle (rectangular, not round).
Slider {
    id: root

    property real origin: from      // fill starts here: from for levels, 0 for ± values like delays

    focusPolicy: Qt.TabFocus
    hoverEnabled: true
    implicitHeight: vertical ? 160 : 22
    implicitWidth: vertical ? 22 : 200

    readonly property real _originPos: (origin - from) / (to - from)

    background: Rectangle {
        x: root.leftPadding + (root.vertical ? (root.availableWidth - width) / 2 : 0)
        y: root.topPadding + (root.vertical ? 0 : (root.availableHeight - height) / 2)
        width: root.vertical ? 12 : root.availableWidth
        height: root.vertical ? root.availableHeight : 12
        radius: Theme.radiusSm
        color: Theme.video

        Rectangle { // fill between origin and value
            readonly property real a: Math.min(root._originPos, root.visualPosition)
            readonly property real b: Math.max(root._originPos, root.visualPosition)
            x: root.vertical ? 2 : a * parent.width
            y: root.vertical ? (1 - b) * parent.height : 2
            width: root.vertical ? parent.width - 4 : (b - a) * parent.width
            height: root.vertical ? (b - a) * parent.height : parent.height - 4
            radius: Theme.radiusSm - 1
            color: Theme.accentSoft
        }
    }

    handle: Rectangle {
        x: root.vertical ? root.leftPadding + (root.availableWidth - width) / 2
                         : root.leftPadding + root.visualPosition * (root.availableWidth - width)
        y: root.vertical ? root.topPadding + root.visualPosition * (root.availableHeight - height)
                         : root.topPadding + (root.availableHeight - height) / 2
        width: root.vertical ? 20 : 6
        height: root.vertical ? 6 : 20
        radius: 3
        color: root.pressed ? Qt.lighter(Theme.accent, 1.15) : Theme.accent
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.textStrong
    }
}
