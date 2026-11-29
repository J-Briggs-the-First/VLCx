import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// "Subtitle Track Delay   [-4.000 s]" + slider + optional scale labels, from "Subtitles.png".
// The value box is editable: type a number and press Enter. Sliders instead of typing (brief §5),
// but typing still works for exact values.
ColumnLayout {
    id: root

    property string label: ""
    property real value: 0
    property real from: 0
    property real to: 1
    property real stepSize: 0.01
    property real origin: from
    property int decimals: 2
    property string unit: ""             // shown after the number, e.g. "s", "×", "px"
    property real displayScale: 1        // value × displayScale is shown (ms shown as s: 0.001)
    property var scaleLabels: []         // e.g. ["-10 s", "0 s", "+10 s"]
    property real resetValue: NaN        // double-click the label to reset, when set
    signal moved(real value)

    function display(v) {
        const shown = v * displayScale
        return (shown > 0 && origin < 0 ? "+" : "") + shown.toFixed(decimals) + (unit ? " " + unit : "")
    }

    Layout.fillWidth: true
    spacing: 6

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        Label {
            Layout.fillWidth: true
            text: root.label
            color: Theme.text
            font.pixelSize: Theme.fontBody
            elide: Text.ElideRight
            MouseArea {
                anchors.fill: parent
                enabled: !isNaN(root.resetValue)
                onDoubleClicked: root.moved(root.resetValue)
            }
        }
        VTextField {
            id: box
            implicitWidth: 104
            implicitHeight: 30
            horizontalAlignment: Text.AlignRight
            text: activeFocus ? text : root.display(root.value)
            onAccepted: {
                const n = parseFloat(text.replace(",", ".").replace(/[^0-9.+\-]/g, ""))
                if (!isNaN(n))
                    root.moved(Math.max(root.from, Math.min(root.to, n / root.displayScale)))
                focus = false
            }
            onActiveFocusChanged: if (activeFocus) { text = (root.value * root.displayScale).toFixed(root.decimals); selectAll() }
        }
    }

    VSlider {
        Layout.fillWidth: true
        from: root.from
        to: root.to
        stepSize: root.stepSize
        origin: root.origin
        value: root.value
        onMoved: root.moved(value)
    }

    RowLayout {
        Layout.fillWidth: true
        visible: root.scaleLabels.length > 0
        Repeater {
            model: root.scaleLabels
            delegate: Label {
                required property string modelData
                required property int index
                Layout.fillWidth: true
                horizontalAlignment: index === 0 ? Text.AlignLeft
                                   : index === root.scaleLabels.length - 1 ? Text.AlignRight : Text.AlignHCenter
                text: modelData
                color: Theme.textMuted
                font.pixelSize: Theme.fontCaption
            }
        }
    }
}
