import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Track popup (brief §3): the subtitle button opens the Subtitles tab, the audio button opens Audio
// (tracks plus output device). Video tracks get a tab, not a bar icon, because they are rarely used.
// The tab strip follows "Subtitles.png": icon + label, accent underline on the active tab.
Popup {
    id: root

    required property VlcPlayer player
    property string tab: "subtitles"          // "audio" | "subtitles" | "video"
    signal addSubtitleRequested()

    // Opens on `which`, or closes when it is already showing that tab (button toggles).
    function toggle(which) {
        if (opened && tab === which) {
            close()
            return
        }
        tab = which
        player.refreshTracks()
        player.refreshAudioDevices()
        open()
    }

    // libVLC names tracks "Track 1 - [English]" or "Title - [English]". Show the language first.
    function splitName(name) {
        const m = /^(.*?) - \[(.+?)\](.*)$/.exec(name)
        if (!m)
            return { primary: name, secondary: "" }
        const rest = (m[1] + m[3]).replace(/^\s*-\s*/, "").trim()
        return { primary: m[2], secondary: rest }
    }

    function formatDelay(ms) {
        if (ms === 0)
            return qsTr("0 ms")
        return (ms > 0 ? "+" : "−") + Math.abs(ms) + " ms"
    }

    width: 340
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
    focus: false

    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fadeIn } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.fadeOut } }

    background: Rectangle {
        color: Theme.surface
        radius: Theme.radiusLg
        border.color: Theme.border
    }

    // ---- building blocks ---------------------------------------------------------------------
    component TabButton: AbstractButton {
        id: tabButton
        required property string key
        required property string iconName
        required property string label
        readonly property bool current: root.tab === key

        Layout.fillWidth: true
        implicitHeight: 40
        focusPolicy: Qt.NoFocus
        hoverEnabled: true
        onClicked: root.tab = key
        Accessible.role: Accessible.PageTab
        Accessible.name: label

        contentItem: Item {
            Row {
                anchors.centerIn: parent
                spacing: 6
                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: tabButton.iconName
                    size: 16
                    color: tabButton.current ? Theme.accent : (tabButton.hovered ? Theme.textStrong : Theme.text)
                }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: tabButton.label
                    color: tabButton.current ? Theme.textStrong : Theme.text
                    font.pixelSize: Theme.fontBody
                }
            }
            Rectangle {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 8; rightMargin: 8 }
                height: 2
                radius: 1
                color: Theme.accent
                visible: tabButton.current
            }
        }
    }

    component SectionLabel: Label {
        Layout.topMargin: 10
        Layout.leftMargin: 10
        Layout.bottomMargin: 2
        color: Theme.textMuted
        font.pixelSize: Theme.fontCaption
    }

    component TrackList: Repeater {
        id: list
        required property var tracks
        required property int currentId
        required property var choose
        model: tracks
        delegate: TrackRow {
            required property var modelData
            readonly property var parts: root.splitName(modelData.name)
            primary: parts.primary
            secondary: parts.secondary
            selected: modelData.id === list.currentId
            onClicked: list.choose(modelData.id)
        }
    }

    // "Delay   [−]  +250 ms  [+]   G / H"
    component DelayRow: RowLayout {
        id: delayRow
        required property string label
        required property int value
        required property string keys
        required property var change
        Layout.fillWidth: true
        Layout.leftMargin: 10
        Layout.rightMargin: 6
        Layout.topMargin: 4
        spacing: 4
        Label {
            Layout.fillWidth: true
            text: delayRow.label
            color: Theme.text
            font.pixelSize: Theme.fontBody
        }
        IconButton {
            iconName: "minus"
            tip: qsTr("Earlier by 50 ms")
            implicitWidth: 24; implicitHeight: 24
            onClicked: delayRow.change(-50)
        }
        Label {
            Layout.preferredWidth: 64
            horizontalAlignment: Text.AlignHCenter
            text: root.formatDelay(delayRow.value)
            color: delayRow.value === 0 ? Theme.textMuted : Theme.accent
            font.pixelSize: Theme.fontBody
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: delayRow.change(-delayRow.value) // click the value to reset
            }
        }
        IconButton {
            iconName: "plus"
            tip: qsTr("Later by 50 ms")
            implicitWidth: 24; implicitHeight: 24
            onClicked: delayRow.change(50)
        }
        Label {
            Layout.leftMargin: 6
            text: delayRow.keys
            color: Theme.textMuted
            font.pixelSize: Theme.fontCaption
        }
    }

    component Divider: Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: 8
        Layout.bottomMargin: 4
        implicitHeight: 1
        color: Theme.border
    }

    // ---- layout ----------------------------------------------------------------------------------
    contentItem: ColumnLayout {
        spacing: 0

        // Tab strip on the darker header, like "Subtitles.png"
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 40
            color: Theme.video
            radius: Theme.radiusLg
            // square off the bottom corners
            Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: Theme.radiusLg; color: Theme.video }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 6
                anchors.rightMargin: 6
                spacing: 0
                TabButton { key: "audio"; iconName: "audio"; label: qsTr("Audio") }
                TabButton { key: "subtitles"; iconName: "subtitles"; label: qsTr("Subtitles") }
                TabButton { key: "video"; iconName: "video"; label: qsTr("Video") }
            }
        }

        Flickable {
            id: flick
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(body.implicitHeight + 16, 380)
            contentHeight: body.implicitHeight + 16
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: flick.contentHeight > flick.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }

            ColumnLayout {
                id: body
                x: 6
                y: 6
                width: flick.width - 12
                spacing: 0

                // --- Audio
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: root.tab === "audio"
                    spacing: 0
                    SectionLabel { text: qsTr("Track") + "   ·   B" }
                    TrackList {
                        tracks: root.player.audioTracks
                        currentId: root.player.audioTrack
                        choose: (id) => root.player.audioTrack = id
                    }
                    SectionLabel {
                        visible: root.player.audioTracks.length === 0
                        text: qsTr("No audio in this media")
                        color: Theme.text
                    }
                    Divider {}
                    SectionLabel { text: qsTr("Output device") }
                    Repeater {
                        model: root.player.audioDevices
                        delegate: TrackRow {
                            required property var modelData
                            primary: modelData.name
                            selected: modelData.id === root.player.audioDevice
                            onClicked: root.player.audioDevice = modelData.id
                        }
                    }
                    SectionLabel {
                        visible: root.player.audioDevices.length === 0
                        text: qsTr("Only the default device is available")
                        color: Theme.text
                    }
                    Divider {}
                    DelayRow {
                        label: qsTr("Audio delay")
                        value: root.player.audioDelay
                        keys: "J / K"
                        change: (d) => root.player.audioDelay = root.player.audioDelay + d
                    }
                }

                // --- Subtitles
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: root.tab === "subtitles"
                    spacing: 0
                    SectionLabel { text: qsTr("Track") + "   ·   V" }
                    TrackList {
                        tracks: root.player.subtitleTracks
                        currentId: root.player.subtitleTrack
                        choose: (id) => root.player.subtitleTrack = id
                    }
                    TrackRow {
                        primary: qsTr("Add subtitle file…")
                        leadingIcon: "plus"
                        alwaysShowIcon: true
                        enabled: root.player.hasMedia
                        opacity: enabled ? 1 : 0.4
                        onClicked: {
                            root.close()
                            root.addSubtitleRequested()
                        }
                    }
                    Divider {}
                    DelayRow {
                        label: qsTr("Subtitle delay")
                        value: root.player.subtitleDelay
                        keys: "G / H"
                        change: (d) => root.player.subtitleDelay = root.player.subtitleDelay + d
                    }
                }

                // --- Video
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: root.tab === "video"
                    spacing: 0
                    SectionLabel { text: qsTr("Track") }
                    TrackList {
                        tracks: root.player.videoTracks
                        currentId: root.player.videoTrack
                        choose: (id) => root.player.videoTrack = id
                    }
                    SectionLabel {
                        visible: root.player.videoTracks.length === 0
                        text: qsTr("No video in this media")
                        color: Theme.text
                    }
                }
            }
        }
    }
}
