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
        keyText: Hotkeys.labels.play_pause
        enabled: root.player.hasMedia
        onTriggered: root.player.togglePause()
    }
    VMenuItem { text: qsTr("Stop"); iconName: "stop"; keyText: Hotkeys.labels.stop; enabled: root.player.hasMedia; onTriggered: root.player.stop() }
    VMenuItem { text: qsTr("Previous item"); iconName: "previous"; keyText: Hotkeys.labels.prev; enabled: root.player.hasMedia; onTriggered: root.player.previous() }
    VMenuItem { text: qsTr("Next item"); iconName: "next"; keyText: Hotkeys.labels.next; enabled: root.player.canNext; onTriggered: root.player.next() }
    // libVLC 3 has no recording API; it arrives with libVLC 4 (guardrails/02).
    VMenuItem { text: qsTr("Record (needs libVLC 4)"); iconName: "record"; keyText: "Shift+R"; enabled: false }
    VMenuItem {
        text: root.app.uiHidden ? qsTr("Show UI") : qsTr("Hide UI")
        iconName: "hideUi"
        keyText: Hotkeys.labels.hide_ui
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
        VMenuItem { text: qsTr("Faster"); keyText: Hotkeys.labels.faster; enabled: root.player.rate < 4; onTriggered: root.app.setRate(root.player.faster()) }
        VMenuItem { text: qsTr("Slower"); keyText: Hotkeys.labels.slower; enabled: root.player.rate > 0.25; onTriggered: root.app.setRate(root.player.slower()) }
        VMenuItem { text: qsTr("Normal speed"); keyText: Hotkeys.labels.rate_normal; enabled: root.player.rate !== 1; onTriggered: root.app.setRate(1) }
        VMenuSeparator {}
        VMenuItem { text: qsTr("Jump forward 10 s"); keyText: Hotkeys.labels.jump_short_forward; enabled: root.player.hasMedia; onTriggered: root.app.jump(10000, "Alt+→") }
        VMenuItem { text: qsTr("Jump back 10 s"); keyText: Hotkeys.labels.jump_short_back; enabled: root.player.hasMedia; onTriggered: root.app.jump(-10000, "Alt+←") }
        VMenuSeparator {}
        VMenuItem { text: qsTr("Add a bookmark"); iconName: "bookmark"; keyText: Hotkeys.labels.bookmark; enabled: root.player.hasMedia; onTriggered: root.app.addBookmark() }
        ChoiceMenu {
            title: qsTr("Bookmarks")
            iconName: "bookmark"
            model: root.app.bookmarks
            textFor: (b) => root.player.formatTime(b.time) + "   " + b.name
            emptyText: qsTr("None yet")
            onChosen: (id) => {
                const b = root.app.bookmarks.find(x => x.id === id)
                if (b) root.player.jump(b.time - root.player.time)
            }
        }
        ChoiceMenu {
            title: qsTr("Chapter")
            iconName: "chapters"
            model: root.player.chapters
            valueRole: "index"
            currentValue: root.player.chapter
            textFor: (c) => root.player.formatTime(c.time) + "   " + c.name
            emptyText: qsTr("No chapters")
            onChosen: (i) => root.player.setChapter(i)
        }
        VMenuItem { text: qsTr("Next chapter"); keyText: Hotkeys.labels.chapter_next; enabled: root.player.chapters.length > 0; onTriggered: root.app.stepChapter(true) }
        VMenuItem { text: qsTr("Previous chapter"); keyText: Hotkeys.labels.chapter_prev; enabled: root.player.chapters.length > 0; onTriggered: root.app.stepChapter(false) }
    }

    VMenu {
        title: qsTr("Video")
        iconName: "video"
        VMenuItem { text: root.app.fullscreen ? qsTr("Exit fullscreen") : qsTr("Fullscreen"); iconName: "fullscreen"; keyText: Hotkeys.labels.fullscreen; onTriggered: root.app.toggleFullscreen() }
        ChoiceMenu {
            title: qsTr("Video track")
            iconName: "video"
            model: root.player.videoTracks
            currentValue: root.player.videoTrack
            emptyText: qsTr("No video")
            onChosen: (id) => root.player.videoTrack = id
        }
        ChoiceMenu {
            title: qsTr("Aspect ratio") + "   " + Hotkeys.labels.aspect_ratio
            iconName: "aspect"
            model: [""].concat(root.surface.ratios())
            currentValue: root.surface.aspectRatio
            textFor: root.ratioLabel
            onChosen: (r) => root.app.setAspect(r, "")
        }
        ChoiceMenu {
            title: qsTr("Crop") + "   " + Hotkeys.labels.crop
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
        VMenuItem { text: qsTr("Take a screenshot"); iconName: "snapshot"; keyText: Hotkeys.labels.snapshot; enabled: root.surface.hasFrame; onTriggered: root.app.takeSnapshot() }
    }

    VMenu {
        title: qsTr("Audio")
        iconName: "audio"
        onAboutToShow: root.player.refreshAudioDevices()
        ChoiceMenu {
            title: qsTr("Audio track") + "   " + Hotkeys.labels.audio_track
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
        VMenuItem { text: root.player.muted ? qsTr("Unmute") : qsTr("Mute"); iconName: root.player.muted ? "speakerMuted" : "speaker"; keyText: Hotkeys.labels.vol_mute; onTriggered: root.player.muted = !root.player.muted }
        VMenuItem { text: qsTr("Volume up"); keyText: Hotkeys.labels.vol_up; onTriggered: root.app.changeVolume(5, "Ctrl+↑") }
        VMenuItem { text: qsTr("Volume down"); keyText: Hotkeys.labels.vol_down; onTriggered: root.app.changeVolume(-5, "Ctrl+↓") }
    }

    VMenu {
        title: qsTr("Subtitle")
        iconName: "subtitles"
        ChoiceMenu {
            title: qsTr("Subtitle track") + "   " + Hotkeys.labels.subtitle_track
            iconName: "subtitles"
            model: root.player.subtitleTracks
            currentValue: root.player.subtitleTrack
            emptyText: qsTr("Nothing playing")
            onChosen: (id) => root.player.subtitleTrack = id
        }
        VMenuItem { text: qsTr("Add subtitle file…"); iconName: "plus"; enabled: root.player.hasMedia; onTriggered: root.app.addSubtitle() }
        VMenuSeparator {}
        VMenuItem { text: qsTr("Delay +50 ms"); keyText: Hotkeys.labels.subdelay_up; enabled: root.player.hasMedia; onTriggered: root.app.shiftDelay("subtitles", 50, "H") }
        VMenuItem { text: qsTr("Delay −50 ms"); keyText: Hotkeys.labels.subdelay_down; enabled: root.player.hasMedia; onTriggered: root.app.shiftDelay("subtitles", -50, "G") }
        VMenuItem { text: qsTr("Reset delay"); enabled: root.player.subtitleDelay !== 0; onTriggered: root.player.subtitleDelay = 0 }
    }

    VMenu {
        title: qsTr("More settings")
        iconName: "settings"
        VMenuItem { text: qsTr("Audio & subtitle tracks…"); iconName: "subtitles"; onTriggered: root.app.openTracks("subtitles") }
        VMenuItem { text: qsTr("Keyboard shortcuts"); iconName: "keyboard"; keyText: Hotkeys.labels.shortcuts; onTriggered: root.app.openShortcuts() }
        VMenuItem { text: qsTr("Settings"); iconName: "settings"; keyText: Hotkeys.labels.settings; onTriggered: root.app.openSettings("") }
    }

    VMenu {
        title: qsTr("Playlist")
        iconName: "queue"
        VMenuItem { text: qsTr("Repeat off"); selected: root.player.loopMode === "off"; onTriggered: root.app.setLoop("off") }
        VMenuItem { text: qsTr("Repeat playlist"); iconName: "loop"; keyText: Hotkeys.labels.loop; selected: root.player.loopMode === "all"; onTriggered: root.app.setLoop("all") }
        VMenuItem { text: qsTr("Repeat album"); iconName: "loop"; selected: root.player.loopMode === "album"; onTriggered: root.app.setLoop("album") }
        VMenuItem { text: qsTr("Repeat song"); iconName: "loop"; selected: root.player.loopMode === "one"; onTriggered: root.app.setLoop("one") }
        VMenuSeparator {}
        VMenuItem { text: qsTr("Shuffle"); iconName: "shuffle"; keyText: Hotkeys.labels.random; selected: root.player.shuffle; onTriggered: root.app.toggleShuffle() }
    }

    OpenMediaMenu {
        app: root.app
        player: root.player
    }

    VMenuItem { text: qsTr("Quit VLCx"); iconName: "quit"; keyText: Hotkeys.labels.quit; onTriggered: Qt.quit() }
}
