import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Sidebar → Audio (brief §5): default track language, delay slider, equalizer with friendly presets
// (each with a picture of its curve) and the full 10-band view from "Settings - audio.png", stereo mode.
ColumnLayout {
    id: root

    required property VlcPlayer player
    required property var app
    // Set from the sidebar (not this layout's own width) so grid cells don't feed back into it.
    property real pageWidth: 360
    readonly property var presets: player.equalizerPresets()
    readonly property var frequencies: player.equalizerFrequencies()
    property bool showBands: false

    function hz(f) { return f >= 1000 ? (f / 1000) + " kHz" : Math.round(f) + " Hz" }

    spacing: 0

    SidebarSection {
        title: qsTr("Defaults")
        LabeledRow {
            label: qsTr("Audio track")
            VComboBox {
                implicitWidth: 170
                model: root.player.audioTracks
                textRole: "name"
                enabled: root.player.audioTracks.length > 0
                currentIndex: root.player.audioTracks.findIndex(t => t.id === root.player.audioTrack)
                onActivated: (i) => root.player.audioTrack = root.player.audioTracks[i].id
            }
        }
        LabeledRow {
            label: qsTr("Preferred language")
            info: qsTr("Chosen automatically for every new item when it has a track in this language. Use a code (eng, fr) or a name (Japanese). Saved in presets.")
            VTextField {
                implicitWidth: 170
                implicitHeight: 30
                placeholderText: qsTr("e.g. eng, Japanese")
                text: root.player.preferredAudioLanguage
                onEditingFinished: root.player.preferredAudioLanguage = text
            }
        }
    }

    SidebarSection {
        title: qsTr("Synchronization")
        SliderSetting {
            label: qsTr("Audio delay") + "  (J / K)"
            value: root.player.audioDelay
            from: -10000; to: 10000; stepSize: 50; origin: 0
            displayScale: 0.001; decimals: 3; unit: "s"
            resetValue: 0
            scaleLabels: ["-10 s", "0 s", "+10 s"]
            onMoved: (v) => root.player.audioDelay = Math.round(v)
        }
    }

    SidebarSection {
        title: qsTr("Equalizer")
        LabeledRow {
            label: qsTr("Enabled")
            VToggle { checked: root.player.equalizerEnabled; onToggled: root.player.equalizerEnabled = checked }
        }
        GridLayout {
            id: eqGrid
            Layout.fillWidth: true
            columns: 3
            columnSpacing: 6
            rowSpacing: 6
            Repeater {
                model: root.presets
                delegate: AbstractButton {
                    id: card
                    required property var modelData
                    readonly property bool chosen: root.player.equalizerEnabled && root.player.equalizerPreset === modelData.index
                    Layout.preferredWidth: (root.pageWidth - 32 - 2 * eqGrid.columnSpacing) / 3
                    implicitHeight: 54
                    focusPolicy: Qt.TabFocus
                    hoverEnabled: true
                    Accessible.name: modelData.name
                    onClicked: {
                        root.player.setEqualizerPreset(modelData.index)
                        root.app.act(qsTr("Equalizer: %1").arg(modelData.name), "")
                    }
                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: card.chosen ? Theme.accentSoft : (card.hovered ? Theme.raised : Qt.darker(Theme.raised, 1.15))
                    }
                    contentItem: ColumnLayout {
                        spacing: 2
                        EqCurve {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.topMargin: 4
                            implicitWidth: 56
                            implicitHeight: 22
                            bands: card.modelData.bands
                            color: card.chosen ? Theme.accent : Theme.text
                        }
                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: card.modelData.name
                            elide: Text.ElideRight
                            color: card.chosen ? Theme.accent : Theme.text
                            font.pixelSize: Theme.fontCaption
                        }
                    }
                }
            }
        }
        VButton {
            text: root.showBands ? qsTr("Hide bands") : qsTr("Customise bands…")
            onClicked: root.showBands = !root.showBands
        }
        // Full view, as in "Settings - audio.png": preamp + 10 vertical sliders with values.
        RowLayout {
            Layout.fillWidth: true
            visible: root.showBands
            spacing: 0
            Repeater {
                model: [-1].concat(root.frequencies.map((f, i) => i))
                delegate: ColumnLayout {
                    required property int modelData
                    readonly property bool preamp: modelData < 0
                    readonly property real db: preamp ? root.player.equalizerPreamp : (root.player.equalizerBands[modelData] || 0)
                    Layout.fillWidth: true
                    spacing: 4
                    VSlider {
                        Layout.alignment: Qt.AlignHCenter
                        orientation: Qt.Vertical
                        implicitHeight: 140
                        from: -20; to: 20; stepSize: 0.5; origin: 0
                        value: parent.db
                        onMoved: parent.preamp ? root.player.equalizerPreamp = value
                                               : root.player.setEqualizerBand(parent.modelData, value)
                    }
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: parent.preamp ? qsTr("Pre") : root.hz(root.frequencies[parent.modelData]).replace(" ", "")
                        color: Theme.textMuted
                        font.pixelSize: 9
                    }
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: parent.db.toFixed(0)
                        color: Theme.text
                        font.pixelSize: 9
                    }
                }
            }
        }
    }

    SidebarSection {
        title: qsTr("Channels")
        divider: false
        ChipGroup {
            columns: 3
            model: [
                { value: 1, label: qsTr("Stereo") }, { value: 2, label: qsTr("Reverse") }, { value: 5, label: qsTr("Dolby Surround") },
                { value: 3, label: qsTr("Left only") }, { value: 4, label: qsTr("Right only") }
            ]
            current: root.player.stereoMode
            onPicked: (v) => root.player.stereoMode = v
        }
    }
}
