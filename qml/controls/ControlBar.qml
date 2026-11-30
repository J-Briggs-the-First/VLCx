import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Bottom control row (guardrails/04-interaction-and-controls.md, "Player layout"; assets/Player.png):
// [prev][PLAY][next] time [thick seek bar] length  [speaker][cone]  [audio][subs][settings][queue]
Rectangle {
    id: root

    required property VlcPlayer player
    readonly property bool hovered: hover.hovered || seek.dragging
    readonly property bool popupOpen: tracks.opened
    signal placeholderClicked(string feature)
    signal addSubtitleRequested()
    signal settingsRequested()
    property bool settingsActive: false
    signal queueRequested()
    property bool queueActive: false
    // Seek bar extras (phase 6): pictures, chapters and bookmarks, and the sound waveform.
    property SeekPreview seekPreview: null
    property var bookmarks: []
    property Waveform waveform: null
    property bool showWave: false
    readonly property alias seekBar: seek

    // Opens the track popup on "audio", "subtitles" or "video" (or closes it if already there).
    function toggleTracks(tab) { tracks.toggle(tab) }
    function closePopups() { tracks.close() }

    implicitHeight: Theme.barHeight
    // With the blue fire behind it, the bar turns see-through so the flames show behind the controls.
    property bool seeThrough: false
    color: seeThrough ? Qt.rgba(Theme.surface.r, Theme.surface.g, Theme.surface.b, 0.68) : Theme.surface

    HoverHandler { id: hover }

    // Swallow clicks so they don't reach the video's double-click/fullscreen handler.
    // …and the wheel over the bar changes the volume (like over the video).
    signal wheelTurned(bool up)
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onWheel: (w) => root.wheelTurned(w.angleDelta.y > 0) }

    // Music gets shuffle and repeat beside the play controls (as streaming apps do); video doesn't need them there.
    readonly property bool music: player.hasMedia && player.mediaKind(player.currentUrl.toString()) === "audio"
    signal loopRequested(string mode)
    signal shuffleRequested()

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        spacing: 6

        IconButton {
            objectName: "shuffleButton"
            visible: root.music
            iconName: "shuffle"
            active: root.player.shuffle
            tip: (root.player.shuffle ? qsTr("Shuffle: on") : qsTr("Shuffle: off")) + "  ·  " + Hotkeys.labels.random
            onClicked: root.shuffleRequested()
        }
        IconButton {
            iconName: "previous"
            tip: qsTr("Previous") + "  ·  " + Hotkeys.labels.prev
            enabled: root.player.hasMedia
            onClicked: root.player.previous()
        }
        PlayButton {
            playing: root.player.playing
            enabled: root.player.hasMedia
            onClicked: root.player.togglePause()
        }
        IconButton {
            iconName: "next"
            tip: qsTr("Next") + "  ·  " + Hotkeys.labels.next
            enabled: root.player.canNext
            onClicked: root.player.next()
        }
        IconButton {   // repeat: off → playlist → album → song
            id: repeatButton
            objectName: "repeatButton"
            visible: root.music
            iconName: "loop"
            active: root.player.loopMode !== "off"
            tip: ({ off: qsTr("Repeat: off"), all: qsTr("Repeat: playlist"), album: qsTr("Repeat: album"), one: qsTr("Repeat: song") })[root.player.loopMode]
                 + "  ·  " + Hotkeys.labels.loop
            onClicked: root.loopRequested(({ off: "all", all: "album", album: "one", one: "off" })[root.player.loopMode])
            Label {   // which repeat: A(lbum) or 1 (song)
                visible: root.player.loopMode === "album" || root.player.loopMode === "one"
                anchors { right: parent.right; bottom: parent.bottom; rightMargin: 2; bottomMargin: 1 }
                text: root.player.loopMode === "one" ? "1" : "A"
                color: Theme.accent
                font.pixelSize: 9
                font.bold: true
            }
        }

        Label {
            Layout.leftMargin: 10
            text: root.player.formatTime(seek.dragging ? seek.shownPosition * root.player.length : root.player.time)
            color: Theme.textMuted
            font.pixelSize: Theme.fontCaption
        }

        SeekBar {
            id: seek
            Layout.fillWidth: true
            Layout.leftMargin: 6
            Layout.rightMargin: 6
            position: root.player.position
            length: root.player.length
            timeFormatter: (ms) => root.player.formatTime(ms)
            enabledSeek: root.player.hasMedia && root.player.length > 0
            onSeekRequested: (p) => root.player.seek(p)
            preview: root.seekPreview
            chapters: root.player.chapters
            bookmarks: root.bookmarks
            peaks: root.showWave && root.waveform && root.waveform.ready && width > 0
                   ? (root.waveform.revision >= 0 ? root.waveform.peaks(Math.floor(width / waveStep)) : []) : []
        }

        Label {
            text: root.player.formatTime(root.player.hasMedia ? root.player.length : 0)
            color: Theme.textMuted
            font.pixelSize: Theme.fontCaption
        }

        IconButton {
            Layout.leftMargin: 10
            iconName: root.player.muted ? "speakerMuted" : "speaker"
            tip: (root.player.muted ? qsTr("Unmute") : qsTr("Mute")) + "  ·  " + Hotkeys.labels.vol_mute
            onClicked: root.player.muted = !root.player.muted
        }
        ConeVolume {
            volume: root.player.volume
            maxVolume: root.player.maxVolume
            muted: root.player.muted
            onVolumeRequested: (v) => {
                if (root.player.muted) root.player.muted = false
                root.player.volume = v
            }
        }

        Item { width: 10 }

        IconButton {
            iconName: "audio"
            tip: qsTr("Audio tracks and output") + "  ·  " + Hotkeys.labels.audio_track
            active: tracks.opened && tracks.tab === "audio"
            onClicked: root.toggleTracks("audio")
        }
        IconButton {
            iconName: "subtitles"
            tip: qsTr("Subtitles") + "  ·  " + Hotkeys.labels.subtitle_track
            active: tracks.opened && tracks.tab === "subtitles"
            onClicked: root.toggleTracks("subtitles")
        }

        // Planned features (guardrails/02-feature-parity.md): visible now so the layout matches the design.
        IconButton {
            iconName: "settings"
            tip: qsTr("Playback, video, audio and subtitle settings") + "  ·  " + Hotkeys.labels.sidebar
            active: root.settingsActive
            onClicked: root.settingsRequested()
        }
        IconButton {
            iconName: "queue"
            tip: qsTr("Queue") + (root.player.queueCount > 0
                 ? "  ·  " + (root.player.queueIndex + 1) + " / " + root.player.queueCount : "")
            active: root.queueActive
            onClicked: root.queueRequested()
        }
    }

    // Anchored above the right end of the bar. Its parent is the bar, so clicks on the bar's own
    // buttons don't dismiss it (they toggle it instead); clicks on the video do.
    TrackPopup {
        id: tracks
        player: root.player
        x: root.width - width - 8
        y: -height - 8
        onAddSubtitleRequested: root.addSubtitleRequested()
    }
}
