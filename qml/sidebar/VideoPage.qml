import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Sidebar → Video (brief §5): picture presets with live previews, fine adjustments, rotation and
// mirroring, aspect/crop, deinterlacing.
ColumnLayout {
    id: root

    required property VlcPlayer player
    required property VideoSurface surface
    required property var app
    // Set from the sidebar (not this layout's own width) so grid cells don't feed back into it.
    property real pageWidth: 360

    readonly property var looks: [
        { name: qsTr("Original"), adjust: {} },
        { name: qsTr("Vivid"), adjust: { contrast: 1.12, saturation: 1.5 } },
        { name: qsTr("Warm"), adjust: { hue: -12, saturation: 1.15, brightness: 1.03 } },
        { name: qsTr("Cool"), adjust: { hue: 14, saturation: 1.05 } },
        { name: qsTr("Cinema"), adjust: { contrast: 1.2, brightness: 0.96, saturation: 0.9, gamma: 0.92 } },
        { name: qsTr("Black & white"), adjust: { saturation: 0, contrast: 1.1 } }
    ]
    property var previews: []

    function refreshPreviews() {
        previews = looks.map(l => surface.previewDataUrl(l.adjust, 192))
    }
    function applyLook(look) {
        player.resetAdjust()
        for (const key in look.adjust)
            player.setAdjust(key, look.adjust[key])
        app.act(qsTr("Picture: %1").arg(look.name), "")
    }
    function isLook(look) {
        const a = player.adjust
        const keys = ["brightness", "contrast", "saturation", "hue", "gamma"]
        const def = { brightness: 1, contrast: 1, saturation: 1, hue: 0, gamma: 1 }
        return keys.every(k => Math.abs(a[k] - (look.adjust[k] !== undefined ? look.adjust[k] : def[k])) < 0.001)
    }

    spacing: 0
    onVisibleChanged: if (visible) refreshPreviews()
    Timer { interval: 3000; repeat: true; running: root.visible; onTriggered: root.refreshPreviews() }
    Connections { target: root.surface; function onHasFrameChanged() { if (root.visible) root.refreshPreviews() } }

    SidebarSection {
        title: qsTr("Picture")
        note: qsTr("Previews use the current frame.")
        GridLayout {
            id: lookGrid
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 8
            rowSpacing: 8
            Repeater {
                model: root.looks
                delegate: AbstractButton {
                    id: tile
                    required property var modelData
                    required property int index
                    readonly property bool chosen: root.isLook(modelData)
                    // Equal cells, whatever the content's implicit width.
                    Layout.preferredWidth: (root.pageWidth - 32 - lookGrid.columnSpacing) / 2   // sidebar width minus section margins
                    implicitHeight: width * 9 / 16 + 26
                    focusPolicy: Qt.TabFocus
                    hoverEnabled: true
                    Accessible.name: modelData.name
                    onClicked: root.applyLook(modelData)
                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: tile.hovered ? Theme.raised : "transparent"
                        border.width: tile.chosen ? 2 : 0
                        border.color: Theme.accent
                    }
                    contentItem: ColumnLayout {
                        spacing: 4
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: width * 9 / 16
                            radius: Theme.radiusSm
                            color: Theme.video
                            clip: true
                            Image {
                                anchors.fill: parent
                                anchors.margins: 2
                                fillMode: Image.PreserveAspectCrop
                                source: root.previews[tile.index] || ""
                                visible: source.toString().length > 0
                            }
                        }
                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: tile.modelData.name
                            color: tile.chosen ? Theme.accent : Theme.text
                            font.pixelSize: Theme.fontCaption
                        }
                    }
                }
            }
        }
    }

    SidebarSection {
        title: qsTr("Adjustments")
        SliderSetting { label: qsTr("Brightness"); value: root.player.adjust.brightness; from: 0; to: 2; stepSize: 0.01; origin: 1; resetValue: 1
                        onMoved: (v) => root.player.setAdjust("brightness", v) }
        SliderSetting { label: qsTr("Contrast"); value: root.player.adjust.contrast; from: 0; to: 2; stepSize: 0.01; origin: 1; resetValue: 1
                        onMoved: (v) => root.player.setAdjust("contrast", v) }
        SliderSetting { label: qsTr("Saturation"); value: root.player.adjust.saturation; from: 0; to: 3; stepSize: 0.01; origin: 1; resetValue: 1
                        onMoved: (v) => root.player.setAdjust("saturation", v) }
        SliderSetting { label: qsTr("Hue"); value: root.player.adjust.hue; from: -180; to: 180; stepSize: 1; origin: 0; decimals: 0; unit: "°"; resetValue: 0
                        onMoved: (v) => root.player.setAdjust("hue", v) }
        SliderSetting { label: qsTr("Gamma"); value: root.player.adjust.gamma; from: 0.1; to: 4; stepSize: 0.01; origin: 1; resetValue: 1
                        onMoved: (v) => root.player.setAdjust("gamma", v) }
        VButton {
            text: qsTr("Reset adjustments")
            enabled: root.player.adjust.enabled
            onClicked: root.player.resetAdjust()
        }
    }

    SidebarSection {
        title: qsTr("Geometry")
        LabeledRow {
            label: qsTr("Rotate")
            ChipGroup {
                width: 200
                columns: 4
                model: [0, 90, 180, 270].map(d => ({ value: d, label: d + "°" }))
                current: root.surface.orientation
                onPicked: (v) => root.surface.orientation = v
            }
        }
        LabeledRow { label: qsTr("Mirror horizontally"); VToggle { checked: root.surface.flipHorizontal; onToggled: root.surface.flipHorizontal = checked } }
        LabeledRow { label: qsTr("Mirror vertically"); VToggle { checked: root.surface.flipVertical; onToggled: root.surface.flipVertical = checked } }
        LabeledRow {
            label: qsTr("Aspect ratio") + "  (A)"
            VComboBox {
                implicitWidth: 140
                model: [""].concat(root.surface.ratios())
                displayText: root.surface.aspectRatio === "" ? qsTr("Default") : root.surface.aspectRatio
                currentIndex: Math.max(0, model.indexOf(root.surface.aspectRatio))
                onActivated: (i) => root.surface.aspectRatio = model[i]
            }
        }
        LabeledRow {
            label: qsTr("Crop") + "  (C)"
            VComboBox {
                implicitWidth: 140
                model: [""].concat(root.surface.ratios())
                displayText: root.surface.crop === "" ? qsTr("None") : root.surface.crop
                currentIndex: Math.max(0, model.indexOf(root.surface.crop))
                onActivated: (i) => root.surface.crop = model[i]
            }
        }
        LabeledRow { label: qsTr("Fill window"); info: qsTr("Zoom to fill the window, cropping the edges instead of showing black bars.")
                     VToggle { checked: root.surface.fill; onToggled: root.surface.fill = checked } }
    }

    SidebarSection {
        title: qsTr("Deinterlacing")
        divider: false
        LabeledRow {
            label: qsTr("Mode")
            info: qsTr("Removes comb-like lines from interlaced video (TV recordings, DVDs). Yadif is a good default.")
            VComboBox {
                implicitWidth: 140
                readonly property var names: ({ "": qsTr("Off"), blend: "Blend", bob: "Bob", linear: "Linear", x: "X",
                                                yadif: "Yadif", yadif2x: "Yadif (2×)", phosphor: "Phosphor", ivtc: "IVTC" })
                model: root.player.deinterlaceModes().map(m => names[m])
                currentIndex: Math.max(0, root.player.deinterlaceModes().indexOf(root.player.deinterlace))
                onActivated: (i) => root.player.deinterlace = root.player.deinterlaceModes()[i]
            }
        }
    }
}
