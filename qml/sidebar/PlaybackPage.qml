import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Sidebar → Playback (brief §5): speed, bookmarks and chapters (brief §8), A→B loop, repeat/shuffle,
// sleep timer, seek-bar options, media information.
ColumnLayout {
    id: root

    required property VlcPlayer player
    required property var app
    property var info: []

    function refreshInfo() { info = player.mediaInfo() }

    spacing: 0
    Connections {
        target: root.player
        function onTracksChanged() { if (root.visible) root.refreshInfo() }
        function onLengthChanged() { if (root.visible) root.refreshInfo() }
    }
    onVisibleChanged: if (visible) refreshInfo()

    SidebarSection {
        title: qsTr("Speed")
        SliderSetting {
            label: qsTr("Playback speed")
            value: root.player.rate
            from: 0.25; to: 4; stepSize: 0.05; origin: 1
            decimals: 2; unit: "×"
            resetValue: 1
            scaleLabels: ["0.25×", "1×", "4×"]
            onMoved: (v) => root.player.rate = v
        }
        ChipGroup {
            model: [0.5, 0.8, 1, 1.25, 1.5, 2].map(r => ({ value: r, label: r + "×" }))
            current: root.player.rate
            columns: 6
            onPicked: (v) => root.player.rate = v
        }
    }

    SidebarSection {
        title: qsTr("Bookmarks and chapters")
        note: root.player.chapters.length > 0 ? qsTr("%n chapter(s). Shift+N / Shift+P move between them.", "", root.player.chapters.length)
                                               : qsTr("Mark moments to come back to.")

        // Chapters from the file (DVDs, MKV, MP4), the playing one highlighted.
        Repeater {
            model: root.player.chapters
            delegate: MarkRow {
                required property var modelData
                iconName: "chapters"
                time: modelData.time
                name: modelData.name
                current: root.player.chapter === modelData.index
                formatter: root.player.formatTime
                onJump: root.player.setChapter(modelData.index)
            }
        }
        Rectangle {
            visible: root.player.chapters.length > 0
            Layout.fillWidth: true
            Layout.topMargin: 4
            Layout.bottomMargin: 4
            implicitHeight: 1
            color: Theme.border
        }
        // Bookmarks you added (Ctrl+B), editable.
        Repeater {
            model: root.app.bookmarks
            delegate: MarkRow {
                required property var modelData
                objectName: "bookmarkRow"
                iconName: "bookmark"
                time: modelData.time
                name: modelData.name
                editable: true
                formatter: root.player.formatTime
                onJump: root.player.jump(modelData.time - root.player.time)
                onRenamed: (text) => root.app.renameBookmark(modelData.id, text)
                onRemoved: root.app.removeBookmark(modelData.id)
            }
        }
        VButton {
            objectName: "addBookmarkButton"
            Layout.topMargin: 4
            text: qsTr("Add a bookmark here") + "   " + Hotkeys.labels.bookmark
            enabled: root.player.hasMedia
            onClicked: root.app.addBookmark()
        }
    }

    SidebarSection {
        title: qsTr("Repeat")
        LabeledRow {
            label: qsTr("Repeat")
            ChipGroup {
                width: 230
                columns: 4
                model: [{ value: "off", label: qsTr("Off") }, { value: "all", label: qsTr("Playlist") },
                        { value: "album", label: qsTr("Album") }, { value: "one", label: qsTr("Song") }]
                current: root.player.loopMode
                onPicked: (v) => root.player.loopMode = v
            }
        }
        LabeledRow {
            label: qsTr("Shuffle")
            VToggle { checked: root.player.shuffle; onToggled: root.player.shuffle = checked }
        }
        LabeledRow {
            label: qsTr("A→B loop")
            info: qsTr("Repeat one part: press at the start (A), then at the end (B). A third press clears it.")
            RowLayout {
                spacing: 6
                Label {
                    text: root.player.loopA < 0 ? qsTr("Off")
                        : root.player.formatTime(root.player.loopA) + (root.player.loopB < 0 ? " → …" : " → " + root.player.formatTime(root.player.loopB))
                    color: root.player.loopA < 0 ? Theme.textMuted : Theme.accent
                    font.pixelSize: Theme.fontCaption
                }
                VButton {
                    implicitHeight: 28
                    leftPadding: 10; rightPadding: 10
                    enabled: root.player.hasMedia
                    text: root.player.loopA < 0 ? qsTr("Set A") : root.player.loopB < 0 ? qsTr("Set B") : qsTr("Clear")
                    onClicked: root.player.toggleAbLoop()
                }
            }
        }
    }

    SidebarSection {
        title: qsTr("Sleep timer")
        note: root.player.sleepRemaining > 0 ? qsTr("Pausing in %1").arg(root.player.formatTime(root.player.sleepRemaining * 1000))
            : root.player.sleepRemaining === -1 ? qsTr("Pausing at the end of this item") : qsTr("Pause playback after a while")
        ChipGroup {
            columns: 4
            model: [
                { value: 0, label: qsTr("Off") }, { value: 15, label: "15 min" }, { value: 30, label: "30 min" },
                { value: 45, label: "45 min" }, { value: 60, label: "1 h" }, { value: 90, label: "1 h 30" },
                { value: 120, label: "2 h" }, { value: -1, label: qsTr("End of item") }
            ]
            current: root.player.sleepRemaining === -1 ? -1 : (root.player.sleepRemaining > 0 ? -2 : 0)
            onPicked: (v) => {
                root.player.setSleepTimer(v)
                root.app.act(v === 0 ? qsTr("Sleep timer off") : v === -1 ? qsTr("Pausing at the end of this item")
                                     : qsTr("Pausing in %1 min").arg(v), "")
            }
        }
    }

    SidebarSection {
        title: qsTr("Seek bar and timeline")
        LabeledRow {
            label: qsTr("Sound waveform on the seek bar")
            info: qsTr("Shows how loud each moment is. Settings → Interface can limit it to music.")
            VToggle {
                checked: AppSettings.values.interface_waveform !== "off"
                onToggled: AppSettings.set("interface_waveform", checked ? "always" : "off")
            }
        }
        LabeledRow {
            label: qsTr("Pictures when pointing at the seek bar")
            VToggle {
                checked: AppSettings.values.interface_seekPreviews === true
                onToggled: AppSettings.set("interface_seekPreviews", checked)
            }
        }
        LabeledRow {
            label: qsTr("Subtitle timeline")
            info: qsTr("See when each line appears, over the sound, and drag to sync. It's on the Subtitles tab.")
            VButton {
                implicitHeight: 28
                leftPadding: 10; rightPadding: 10
                text: qsTr("Show")
                onClicked: root.app.openSidebar("subtitles")
            }
        }
        LabeledRow { label: qsTr("Reverse playback"); info: qsTr("Not supported by the libVLC 3 engine for most formats."); VToggle { enabled: false } }
    }

    SidebarSection {
        title: qsTr("Media information")
        divider: false
        Label {
            visible: root.info.length === 0
            text: qsTr("Nothing playing")
            color: Theme.textMuted
            font.pixelSize: Theme.fontBody
        }
        Repeater {
            model: root.info
            delegate: ColumnLayout {
                required property var modelData
                required property int index
                Layout.fillWidth: true
                spacing: 2
                Label {   // section header when the section changes
                    visible: index === 0 || root.info[index - 1].section !== modelData.section
                    Layout.topMargin: index === 0 ? 0 : 8
                    text: modelData.section
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontCaption
                    font.capitalization: Font.AllUppercase
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        Layout.preferredWidth: 96
                        text: modelData.label
                        color: Theme.textMuted
                        font.pixelSize: Theme.fontBody
                    }
                    Label {
                        Layout.fillWidth: true
                        text: modelData.value
                        textFormat: Text.PlainText
                        wrapMode: Text.WrapAnywhere
                        maximumLineCount: 3
                        elide: Text.ElideRight
                        color: Theme.textStrong
                        font.pixelSize: Theme.fontBody
                    }
                }
            }
        }
    }
}
