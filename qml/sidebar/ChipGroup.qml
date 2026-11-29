import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Segmented choice from the "Theme: Dark | Light | System" control in "Settings - global.png":
// dark cells, the chosen one in soft accent with accent text. Wraps onto several rows when needed.
Flow {
    id: root

    property var model: []            // [{ value, label }] or plain values
    property var current
    property int columns: 0           // 0 = size to content
    signal picked(var value)

    function valueOf(e) { return (e !== null && typeof e === "object") ? e.value : e }
    function labelOf(e) { return (e !== null && typeof e === "object") ? e.label : String(e) }

    Layout.fillWidth: true
    spacing: 4

    Repeater {
        model: root.model
        delegate: AbstractButton {
            id: chip
            required property var modelData
            readonly property bool chosen: root.valueOf(modelData) === root.current
            width: root.columns > 0 ? (root.width - root.spacing * (root.columns - 1)) / root.columns
                                    : Math.max(44, chipLabel.implicitWidth + 20)
            height: 30
            focusPolicy: Qt.TabFocus
            hoverEnabled: true
            Accessible.role: Accessible.RadioButton
            Accessible.name: root.labelOf(modelData)
            Accessible.checked: chosen
            onClicked: root.picked(root.valueOf(modelData))
            contentItem: Label {
                id: chipLabel
                text: root.labelOf(chip.modelData)
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                color: chip.chosen ? Theme.accent : (chip.hovered ? Theme.textStrong : Theme.text)
                font.pixelSize: Theme.fontBody
            }
            background: Rectangle {
                radius: Theme.radiusSm
                color: chip.chosen ? Theme.accentSoft : (chip.hovered ? Theme.raised : Qt.darker(Theme.raised, 1.15))
                border.width: chip.visualFocus ? 2 : 0
                border.color: Theme.accent
            }
        }
    }
}
