import QtQuick
import QtQuick.Controls
import VLCx

// Right-click menu (brief §3, "right-click menu.png"): kept because people expect every setting there,
// cleaned up, with Hide UI added. Top-level order follows the Figma frame.
VMenu {
    id: root

    required property var app
    required property VlcPlayer player
    required property VideoSurface surface

    menuWidth: 270

    function ratioLabel(r) { return r === "" ? qsTr("Default") : r }

    VMenuItem {
        text: root.player.playing ? qsTr("Pause") : qsTr("Play")
        iconName: root.player.playing ? "pause" : "play"
        keyText: "Space"
        enabled: root.player.hasMedia
        onTriggered: root.player.togglePause()
    }
    VMenuItem { text: qsTr("Stop"); iconName: "stop"; keyText: "S"; enabled: root.player.hasMedia; onTriggered: root.player.stop() }
    VMenuItem { text: qsTr("Previous item"); iconName: "previous"; keyText: "P"; enabled: root.player.hasMedia; onTriggered: root.player.previous() }
    VMenuItem { text: qsTr("Next item"); iconName: "next"; keyText: "N"; enabled: root.player.canNext; onTriggered: root.player.next() }
    // libVLC 3 has no recording API; it arrives with libVLC 4 (guardrails/02).
    VMenuItem { text: qsTr("Record (needs libVLC 4)"); iconName: "record"; keyText: "Shift+R"; enabled: false }
    VMenuItem {
        text: root.app.uiHidden ? qsTr("Show UI") : qsTr("Hide UI")
        iconName: "hideUi"
        keyText: "Ctrl+\\"
        onTriggered: root.app.toggleHideUi()
    }

    VMenu {
        title: qsTr("Playback")
        iconName: "playback"
        ChoiceMenu {
            title: qsTr("Speed")
            iconName: "speed"
            model: root.player.speeds()
            currentValue: root.player.rate
            textFor: (r) => (r === 1 ? qsTr("Normal") : r + "×")
            onChosen: (r) => root.app.setRate(r)
        }
        VMenuItem { text: qsTr("Faster"); keyText: "+"; enabled: root.player.rate < 4; onTriggered: root.app.setRate(root.player.faster()) }
        VMenuItem { text: qsTr("Slower"); keyText: "-"; enabled: root.player.rate > 0.25; onTriggered: root.app.setRate(root.player.slower()) }
        VMenuItem { text: qsTr("Normal speed"); keyText: "="; enabled: root.player.rate !== 1; onTriggered: root.app.setRate(1) }
        VMenuSeparator {}
        VMenuItem { text: qsTr("Jump forward 10 s"); keyText: "Alt+→"; enabled: root.player.hasMedia; onTriggered: root.app.jump(10000, "Alt+→") }
        VMenuItem { text: qsTr("Jump back 10 s"); keyText: "Alt+←"; enabled: root.player.hasMedia; onTriggered: root.app.jump(-10000, "Alt+←") }
    }

    VMenu {
        title: qsTr("Video")
        iconName: "video"
        VMenuItem { text: root.app.fullscreen ? qsTr("Exit fullscreen") : qsTr("Fullscreen"); iconName: "fullscreen"; keyText: "F"; onTriggered: root.app.toggleFullscreen() }
        ChoiceMenu {
            title: qsTr("Video track")
            iconName: "video"
            model: root.player.videoTracks
            currentValue: root.player.videoTrack
            emptyText: qsTr("No video")
            onChosen: (id) => root.player.videoTrack = id
        }
        ChoiceMenu {
            title: qsTr("Aspect ratio") + "   A"
            iconName: "aspect"
            model: [""].concat(root.surface.ratios())
            currentValue: root.surface.aspectRatio
            textFor: root.ratioLabel
            onChosen: (r) => root.app.setAspect(r, "")
        }
        ChoiceMenu {
            title: qsTr("Crop") + "   C"
            iconName: "crop"
            model: [""].concat(root.surface.ratios())
            currentValue: root.surface.crop
            textFor: root.ratioLabel
            onChosen: (r) => root.app.setCrop(r, "")
        }
        VMenuItem {
            text: qsTr("Fill window")
            iconName: "fullscreen"
            selected: root.surface.fill
            onTriggered: root.surface.fill = !root.surface.fill
        }
        VMenuSeparator {}
        VMenuItem { text: qsTr("Take snapshot"); iconName: "snapshot"; keyText: "Shift+S"; enabled: root.surface.hasFrame; onTriggered: root.app.takeSnapshot() }
    }

    VMenu {
        title: qsTr("Audio")
        iconName: "audio"
        onAboutToShow: root.player.refreshAudioDevices()
        ChoiceMenu {
            title: qsTr("Audio track") + "   B"
            iconName: "audio"
            model: root.player.audioTracks
            currentValue: root.player.audioTrack
            emptyText: qsTr("No audio")
            onChosen: (id) => root.player.audioTrack = id
        }
        ChoiceMenu {
            title: qsTr("Output device")
            iconName: "speaker"
            model: root.player.audioDevices
            currentValue: root.player.audioDevice
            emptyText: qsTr("Default device only")
            onChosen: (id) => root.player.audioDevice = id
        }
        ChoiceMenu {
            title: qsTr("Stereo mode")
            iconName: "speaker"
            model: [
                { id: 1, name: qsTr("Stereo") },
                { id: 2, name: qsTr("Reverse stereo") },
                { id: 3, name: qsTr("Left only") },
                { id: 4, name: qsTr("Right only") },
                { id: 5, name: qsTr("Dolby Surround") }
            ]
            currentValue: root.player.stereoMode
            onChosen: (id) => root.player.stereoMode = id
        }
        VMenuSeparator {}
        VMenuItem { text: root.player.muted ? qsTr("Unmute") : qsTr("Mute"); iconName: root.player.muted ? "speakerMuted" : "speaker"; keyText: "M"; onTriggered: root.player.muted = !root.player.muted }
        VMenuItem { text: qsTr("Volume up"); keyText: "Ctrl+↑"; onTriggered: root.app.changeVolume(5, "Ctrl+↑") }
        VMenuItem { text: qsTr("Volume down"); keyText: "Ctrl+↓"; onTriggered: root.app.changeVolume(-5, "Ctrl+↓") }
    }

    VMenu {
        title: qsTr("Subtitle")
        iconName: "subtitles"
        ChoiceMenu {
            title: qsTr("Subtitle track") + "   V"
            iconName: "subtitles"
            model: root.player.subtitleTracks
            currentValue: root.player.subtitleTrack
            emptyText: qsTr("Nothing playing")
            onChosen: (id) => root.player.subtitleTrack = id
        }
        VMenuItem { text: qsTr("Add subtitle file…"); iconName: "plus"; enabled: root.player.hasMedia; onTriggered: root.app.addSubtitle() }
        VMenuSeparator {}
        VMenuItem { text: qsTr("Delay +50 ms"); keyText: "H"; enabled: root.player.hasMedia; onTriggered: root.app.shiftDelay("subtitles", 50, "H") }
        VMenuItem { text: qsTr("Delay −50 ms"); keyText: "G"; enabled: root.player.hasMedia; onTriggered: root.app.shiftDelay("subtitles", -50, "G") }
        VMenuItem { text: qsTr("Reset delay"); enabled: root.player.subtitleDelay !== 0; onTriggered: root.player.subtitleDelay = 0 }
    }

    VMenu {
        title: qsTr("More settings")
        iconName: "settings"
        VMenuItem { text: qsTr("Audio & subtitle tracks…"); iconName: "subtitles"; onTriggered: root.app.openTracks("subtitles") }
        VMenuItem { text: qsTr("Keyboard shortcuts (coming soon)"); iconName: "keyboard"; enabled: false }
        VMenuItem { text: qsTr("Settings (coming soon)"); iconName: "settings"; keyText: "Ctrl+P"; enabled: false }
    }

    VMenu {
        title: qsTr("Playlist")
        iconName: "queue"
        VMenuItem { text: qsTr("No loop"); selected: root.player.loopMode === "off"; onTriggered: root.app.setLoop("off") }
        VMenuItem { text: qsTr("Loop all"); iconName: "loop"; keyText: "L"; selected: root.player.loopMode === "all"; onTriggered: root.app.setLoop("all") }
        VMenuItem { text: qsTr("Loop one"); iconName: "loop"; selected: root.player.loopMode === "one"; onTriggered: root.app.setLoop("one") }
        VMenuSeparator {}
        VMenuItem { text: qsTr("Shuffle"); iconName: "shuffle"; keyText: "R"; selected: root.player.shuffle; onTriggered: root.app.toggleShuffle() }
    }

    OpenMediaMenu {
        app: root.app
        player: root.player
    }

    VMenuItem { text: qsTr("Quit VLCx"); iconName: "quit"; keyText: "Ctrl+Q"; onTriggered: Qt.quit() }
}
