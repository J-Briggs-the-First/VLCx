import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Sidebar → Subtitles, laid out like "Subtitles.png": Defaults, Synchronization, Appearance.
// Appearance offers relative sizes or precise pixel sizes (brief §5). libVLC 3 only reads text style
// when its engine starts, so style changes are drafted here and applied with one button.
ColumnLayout {
    id: root

    required property VlcPlayer player
    required property var app

    // Draft style, edited freely, sent with Apply.
    property var draft: ({})
    readonly property bool dirty: JSON.stringify(draft) !== JSON.stringify(player.subtitleStyle)
    function set(key, value) {
        const d = Object.assign({}, draft)
        if (value === undefined || value === "" || value === null) delete d[key]; else d[key] = value
        draft = d
    }
    function val(key, fallback) { return draft[key] !== undefined ? draft[key] : fallback }

    spacing: 0
    onVisibleChanged: if (visible) draft = Object.assign({}, player.subtitleStyle)
    Connections { target: root.player; function onSubtitleStyleChanged() { root.draft = Object.assign({}, root.player.subtitleStyle) } }

    SidebarSection {
        title: qsTr("Defaults")
        LabeledRow {
            label: qsTr("Subtitle track")
            VComboBox {
                implicitWidth: 170
                model: root.player.subtitleTracks
                textRole: "name"
                enabled: root.player.subtitleTracks.length > 0
                currentIndex: root.player.subtitleTracks.findIndex(t => t.id === root.player.subtitleTrack)
                onActivated: (i) => root.player.subtitleTrack = root.player.subtitleTracks[i].id
            }
        }
        LabeledRow {
            label: qsTr("Preferred language")
            info: qsTr("Picked automatically on every new episode: no more re-selecting the track each time. A code (eng, fr) or a name (English). “none” starts with subtitles off.")
            VTextField {
                implicitWidth: 170
                implicitHeight: 30
                placeholderText: qsTr("e.g. eng, none")
                text: root.player.preferredSubtitleLanguage
                onEditingFinished: root.player.preferredSubtitleLanguage = text
            }
        }
        VButton {
            text: qsTr("Add subtitle file…")
            enabled: root.player.hasMedia
            onClicked: root.app.addSubtitle()
        }
    }

    SidebarSection {
        title: qsTr("Synchronization")
        note: qsTr("Positive values show subtitles later.")
        SliderSetting {
            label: qsTr("Subtitle delay") + "  (G / H)"
            value: root.player.subtitleDelay
            from: -10000; to: 10000; stepSize: 50; origin: 0
            displayScale: 0.001; decimals: 3; unit: "s"
            resetValue: 0
            scaleLabels: ["-10 s", "0 s", "+10 s"]
            onMoved: (v) => root.player.subtitleDelay = Math.round(v)
        }
    }

    SidebarSection {
        title: qsTr("Timeline")
        note: qsTr("When each line appears, over the sound. Drag to sync.")
        SubtitleTimeline {
            id: timeline
            objectName: "subtitleTimeline"
            player: root.player
            app: root.app
            waveform: root.app.waveformData
        }
    }

    SidebarSection {
        title: qsTr("Appearance")
        LabeledRow {
            label: qsTr("Size")
            ChipGroup {
                width: 170
                columns: 2
                model: [{ value: "relative", label: qsTr("Relative") }, { value: "precise", label: qsTr("Precise") }]
                current: root.val("fontSize", 0) > 0 ? "precise" : "relative"
                onPicked: (v) => root.set("fontSize", v === "precise" ? 48 : undefined)
            }
        }
        ChipGroup {
            visible: !(root.val("fontSize", 0) > 0)
            columns: 3
            model: [
                { value: "smaller", label: qsTr("Smaller") }, { value: "small", label: qsTr("Small") }, { value: "normal", label: qsTr("Normal") },
                { value: "large", label: qsTr("Large") }, { value: "larger", label: qsTr("Larger") }, { value: "auto", label: qsTr("Auto") }
            ]
            current: root.val("size", "auto")
            onPicked: (v) => root.set("size", v)
        }
        SliderSetting {
            visible: root.val("fontSize", 0) > 0
            label: qsTr("Font size")
            value: root.val("fontSize", 48)
            from: 10; to: 160; stepSize: 1; decimals: 0; unit: "px"
            onMoved: (v) => root.set("fontSize", Math.round(v))
        }
        LabeledRow { label: qsTr("Text colour"); ColorField { value: root.val("color", "#FFFFFF"); onPicked: (c) => root.set("color", c) } }
        LabeledRow { label: qsTr("Outline colour"); ColorField { value: root.val("outlineColor", "#000000"); onPicked: (c) => root.set("outlineColor", c) } }
        LabeledRow {
            label: qsTr("Outline")
            ChipGroup {
                width: 200
                columns: 4
                model: [{ value: "none", label: qsTr("None") }, { value: "thin", label: qsTr("Thin") },
                        { value: "normal", label: qsTr("Normal") }, { value: "thick", label: qsTr("Thick") }]
                current: root.val("outline", "normal")
                onPicked: (v) => root.set("outline", v)
            }
        }
        LabeledRow { label: qsTr("Bold"); VToggle { checked: root.val("bold", false); onToggled: root.set("bold", checked || undefined) } }
        SliderSetting {
            label: qsTr("Background box")
            value: root.val("backgroundOpacity", 0)
            from: 0; to: 255; stepSize: 5; decimals: 0
            displayScale: 100 / 255; unit: "%"
            onMoved: (v) => root.set("backgroundOpacity", v > 0 ? Math.round(v) : undefined)
        }
        SliderSetting {
            label: qsTr("Raise from bottom")
            value: root.val("margin", 0)
            from: 0; to: 400; stepSize: 5; decimals: 0; unit: "px"
            onMoved: (v) => root.set("margin", v > 0 ? Math.round(v) : undefined)
        }
        LabeledRow {
            label: qsTr("Font")
            VTextField {
                implicitWidth: 170
                implicitHeight: 30
                placeholderText: qsTr("Default font")
                text: root.val("font", "")
                onEditingFinished: root.set("font", text.trim())
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: root.dirty ? qsTr("Applying restarts playback for a moment, at the same position.") : ""
                color: Theme.textMuted
                font.pixelSize: Theme.fontCaption
            }
            VButton { text: qsTr("Default"); enabled: Object.keys(root.draft).length > 0; onClicked: root.draft = ({}) }
            VButton {
                text: qsTr("Apply")
                primary: true
                enabled: root.dirty
                onClicked: {
                    root.player.setSubtitleStyle(root.draft)
                    root.app.act(qsTr("Subtitle style applied"), "")
                }
            }
        }
    }
}
