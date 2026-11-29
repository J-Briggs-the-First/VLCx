import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window
import VLCx

// Player window. Behaviour rules: guardrails/04-interaction-and-controls.md.
ApplicationWindow {
    id: win

    required property VlcPlayer player

    width: 1280
    height: 720
    minimumWidth: 640
    minimumHeight: 360
    visible: true
    color: Theme.video
    title: player.hasMedia ? player.title + " — VLCx" : "VLCx"
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody

    readonly property bool fullscreen: visibility === Window.FullScreen
    property bool uiHidden: false        // Ctrl+\ "Hide UI"
    property bool sidebarOpen: false     // Ctrl+E, the bar's settings button
    property string activePreset: ""
    property string presetAppliedFor: "" // URL the folder preset was last applied to
    property bool pointerActive: true    // the mouse moved recently
    readonly property bool chromeVisible: !uiHidden
        && (!player.playing || pointerActive || topBar.hovered || controlBar.hovered || controlBar.popupOpen || moreMenu.opened || sidebarOpen)

    function poke() {
        pointerActive = true
        idleTimer.restart()
    }
    function toggleFullscreen() {
        if (fullscreen) win.showNormal(); else win.showFullScreen()
    }
    function act(message, shortcut) { osd.show(message, shortcut) }
    function jump(ms, shortcut) {
        if (!player.hasMedia) return
        player.jump(ms)
        act((ms > 0 ? "+" : "−") + formatJump(Math.abs(ms)) + "   " + win.player.formatTime(player.time), shortcut)
    }
    function formatJump(ms) { return ms >= 60000 ? (ms / 60000) + " min" : (ms / 1000) + " s" }
    // Used by the --panel developer option (screenshots of each surface).
    function openPanel(name) {
        switch (String(name)) {
        case "context": contextMenu.popup(win.contentItem, win.width / 2 - 135, 60); break
        case "more": openMoreMenu(); break
        case "network": openNetwork(); break
        case "capture": openCapture(); break
        case "convert": openConvert(); break
        case "stream": openStream(); break
        case "about": showAbout(); break
        case "snapshot": setCrop("1:1", ""); takeSnapshot(); break
        case "sidebar-playback": case "sidebar-video": case "sidebar-audio": case "sidebar-subtitles":
            openSidebar(String(name).split("-")[1]); break
        default: controlBar.toggleTracks(String(name))
        }
    }

    // ---- Actions shared by menus, hotkeys and buttons ------------------------------------------
    function openSidebar(tab) {
        if (tab) sidebar.tab = tab
        sidebarOpen = true
    }
    function toggleSidebar() { sidebarOpen = !sidebarOpen }

    // ---- Presets (brief §5) ----------------------------------------------------------------------
    function captureAll() { return { player: player.captureSettings(), video: video.captureSettings() } }
    function applyPreset(name, automatic) {
        const p = presets.preset(name)
        if (!p.player && !p.video) return
        activePreset = name
        video.applySettings(p.video || {})
        player.applySettings(p.player || {})
        act(automatic ? qsTr("Preset “%1” (this folder)").arg(name) : qsTr("Preset “%1” applied").arg(name), "")
    }
    // A new item from a folder with a preset starts with that preset. Runs after playIndex returns,
    // and once per URL, so an engine restart or loop doesn't undo changes made since.
    function applyFolderPreset() {
        const url = player.currentUrl.toString()
        if (url === presetAppliedFor) return
        presetAppliedFor = url
        const name = presets.presetForUrl(player.currentUrl)
        if (name !== "") applyPreset(name, true)
    }
    function openMoreMenu() { moreMenu.popup(win.contentItem, 8, topBar.height + 4) }
    function openFile() { fileDialog.open() }
    function openFolder() { folderDialog.open() }
    function openNetwork() { networkDialog.open() }
    function openCapture() { captureDialog.open() }
    function openConvert() { convertDialog.mode = "convert"; convertDialog.open() }
    function openStream() { convertDialog.mode = "stream"; convertDialog.open() }
    function showAbout() { aboutDialog.open() }
    function addSubtitle() { subtitleDialog.open() }
    function openTracks(tab) { controlBar.toggleTracks(tab) }
    function openClipboard() {
        const url = AppUtils.mediaUrlFromText(AppUtils.clipboardText())
        if (url.toString().length === 0) {
            act(qsTr("The clipboard doesn't hold a link or file path"), "Ctrl+V")
            return
        }
        player.openUrls([url])
        act(qsTr("Opening %1").arg(AppUtils.fileName(url)), "Ctrl+V")
    }
    function toggleHideUi() {
        uiHidden = !uiHidden
        act(uiHidden ? qsTr("Interface hidden") : qsTr("Interface shown"), "Ctrl+\\")
    }
    function setRate(r, shortcut) {
        player.rate = r
        act(qsTr("Speed %1×").arg(player.rate), shortcut || "")
    }
    function setAspect(r, shortcut) {
        video.aspectRatio = r
        act(qsTr("Aspect ratio: %1").arg(r === "" ? qsTr("default") : r), shortcut)
    }
    function setCrop(r, shortcut) {
        video.crop = r
        act(qsTr("Crop: %1").arg(r === "" ? qsTr("none") : r), shortcut)
    }
    // A / C: step through "", 16:9, 4:3, … like VLC.
    function nextRatio(current) {
        const list = [""].concat(video.ratios())
        return list[(list.indexOf(current) + 1) % list.length]
    }
    function setLoop(mode) {
        player.loopMode = mode
        act(mode === "all" ? qsTr("Loop all") : mode === "one" ? qsTr("Loop one") : qsTr("Loop off"), "L")
    }
    function toggleShuffle() {
        player.shuffle = !player.shuffle
        act(player.shuffle ? qsTr("Shuffle on") : qsTr("Shuffle off"), "R")
    }
    function takeSnapshot() {
        const file = video.saveSnapshot(AppUtils.snapshotDirectory())
        act(file.length > 0 ? qsTr("Snapshot saved to Pictures/VLCx: %1").arg(AppUtils.fileName(AppUtils.localFileUrl(file)))
                           : qsTr("No picture to save"), "Shift+S")
    }
    function cycleTrack(kind) {
        if (!player.hasMedia) return
        if (kind === "audio") {
            const name = player.cycleAudioTrack()
            act(qsTr("Audio track: %1").arg(name || qsTr("none")), "B")
        } else {
            const name = player.cycleSubtitleTrack()
            act(qsTr("Subtitles: %1").arg(name || qsTr("none")), "V")
        }
    }
    function shiftDelay(kind, deltaMs, shortcut) {
        if (!player.hasMedia) return
        if (kind === "audio") {
            player.audioDelay = player.audioDelay + deltaMs
            act(qsTr("Audio delay %1 ms").arg(player.audioDelay), shortcut)
        } else {
            player.subtitleDelay = player.subtitleDelay + deltaMs
            act(qsTr("Subtitle delay %1 ms").arg(player.subtitleDelay), shortcut)
        }
    }
    function changeVolume(delta, shortcut) {
        player.changeVolume(delta)
        act(qsTr("Volume %1 %").arg(player.volume), shortcut)
    }

    Timer {
        id: idleTimer
        interval: Theme.hideDelay
        onTriggered: win.pointerActive = false
    }

    // ---- Stage: video and its chrome; narrows when the sidebar opens (brief §5) -----------------
    Item {
        id: stage
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
        width: win.width - (win.sidebarOpen ? sidebar.width : 0)

        // ---- Video ------------------------------------------------------------------------------
        VideoSurface {
            id: video
            anchors.fill: parent
            player: win.player
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            cursorShape: win.fullscreen && !win.chromeVisible ? Qt.BlankCursor : Qt.ArrowCursor
            onPositionChanged: win.poke()
            onClicked: (mouse) => { if (mouse.button === Qt.RightButton) contextMenu.popup() }
            onDoubleClicked: (mouse) => { if (mouse.button === Qt.LeftButton) win.toggleFullscreen() }
            onWheel: (w) => win.changeVolume(w.angleDelta.y > 0 ? 5 : -5, qsTr("Wheel"))
        }

        DropArea {
            anchors.fill: parent
            onDropped: (drop) => { if (drop.hasUrls) win.player.openUrls(drop.urls) }
        }

        EmptyState {
            anchors.centerIn: parent
            visible: !win.player.hasMedia || (win.player.errorString.length > 0 && !video.hasFrame)
            errorText: win.player.errorString
            onOpenRequested: fileDialog.open()
        }

        // Audio-only media: no frames, so show what is playing (music view comes with the library, brief §6).
        ColumnLayout {
            anchors.centerIn: parent
            visible: win.player.hasMedia && win.player.playing && !video.hasFrame
            spacing: 12
            Icon { Layout.alignment: Qt.AlignHCenter; name: "audio"; size: 48; color: Theme.accent }
            Label {
                Layout.alignment: Qt.AlignHCenter
                text: win.player.title
                color: Theme.text
                font.pixelSize: Theme.fontHeader
            }
        }

        // ---- Chrome -----------------------------------------------------------------------------
        TopBar {
            id: topBar
            anchors { left: parent.left; right: parent.right; top: parent.top }
            player: win.player
            fullscreen: win.fullscreen
            opacity: win.chromeVisible ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: win.chromeVisible ? Theme.fadeIn : Theme.fadeOut } }
            onToggleFullscreen: win.toggleFullscreen()
            onMenuClicked: win.openMoreMenu()
        }

        ControlBar {
            id: controlBar
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            player: win.player
            opacity: win.chromeVisible ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: win.chromeVisible ? Theme.fadeIn : Theme.fadeOut } }
            onPlaceholderClicked: (feature) => win.act(qsTr("%1 — coming soon").arg(feature), "")
            onAddSubtitleRequested: subtitleDialog.open()
            settingsActive: win.sidebarOpen
            onSettingsRequested: win.toggleSidebar()
        }

        Osd {
            id: osd
            anchors.horizontalCenter: parent.horizontalCenter
            y: topBar.visible ? topBar.height + 16 : 16
        }
    }

    MediaSidebar {
        id: sidebar
        visible: win.sidebarOpen
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
        width: Math.max(340, Math.min(420, win.width * 0.34))
        player: win.player
        surface: video
        presets: presets
        app: win
        onCloseRequested: win.sidebarOpen = false
    }

    FileDialog {
        id: subtitleDialog
        title: qsTr("Add subtitle file")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Subtitles") + " (*.srt *.ass *.ssa *.vtt *.sub *.idx *.smi *.sami *.txt *.usf *.ttml)",
                      qsTr("All files") + " (*)"]
        onAccepted: {
            if (win.player.addSubtitleFile(selectedFile))
                win.act(qsTr("Subtitle added: %1").arg(decodeURIComponent(selectedFile.toString().split("/").pop())), "")
        }
    }

    FileDialog {
        id: fileDialog
        title: qsTr("Open media")
        fileMode: FileDialog.OpenFiles
        onAccepted: win.player.openUrls(selectedFiles)
    }

    FolderDialog {
        id: folderDialog
        title: qsTr("Open folder")
        onAccepted: {
            const n = win.player.openFolder(selectedFolder)
            win.act(n > 0 ? qsTr("%n item(s) queued", "", n) : qsTr("No audio or video files in that folder"), "Ctrl+F")
        }
    }

    PresetStore { id: presets }
    Connections {
        target: win.player
        function onMediaChanged() { Qt.callLater(win.applyFolderPreset) }
    }

    // ---- Menus (brief §3) ------------------------------------------------------------------------
    PlayerContextMenu {
        id: contextMenu
        app: win
        player: win.player
        surface: video
    }

    MoreMenu {
        id: moreMenu
        app: win
        player: win.player
    }

    // ---- Dialogs (brief §7) ----------------------------------------------------------------------
    MediaConverter {
        id: converter
        onFinished: (ok) => {
            if (mode === "convert")
                win.act(ok ? qsTr("Conversion finished") : (errorString || qsTr("Conversion stopped")), "")
        }
    }
    NetworkDialog { id: networkDialog; player: win.player }
    CaptureDialog { id: captureDialog; player: win.player }
    ConvertDialog { id: convertDialog; player: win.player; converter: converter }
    AboutDialog { id: aboutDialog }

    // ---- Hotkeys: VLC 3 defaults first, then documented VLCx additions ------------------------
    Shortcut { sequence: "Space"; onActivated: { win.player.togglePause(); win.act(win.player.playing ? qsTr("Pause") : qsTr("Play"), "Space") } }
    Shortcut { sequence: "S"; onActivated: { win.player.stop(); win.act(qsTr("Stop"), "S") } }
    Shortcut { sequence: "N"; onActivated: { win.player.next(); win.act(qsTr("Next"), "N") } }
    Shortcut { sequence: "P"; onActivated: { win.player.previous(); win.act(qsTr("Previous"), "P") } }
    Shortcut { sequence: "F"; onActivated: win.toggleFullscreen() }
    Shortcut { sequence: "Esc"; enabled: (win.fullscreen || win.sidebarOpen) && !controlBar.popupOpen
               onActivated: { if (win.sidebarOpen) win.sidebarOpen = false; else win.showNormal() } }
    Shortcut { sequence: "Ctrl+E"; onActivated: win.toggleSidebar() }
    Shortcut { sequence: "Shift+Left";     onActivated: win.jump(-3000, "Shift+←") }
    Shortcut { sequence: "Shift+Right";    onActivated: win.jump(3000, "Shift+→") }
    Shortcut { sequence: "Alt+Left";       onActivated: win.jump(-10000, "Alt+←") }
    Shortcut { sequence: "Alt+Right";      onActivated: win.jump(10000, "Alt+→") }
    Shortcut { sequence: "Ctrl+Left";      onActivated: win.jump(-60000, "Ctrl+←") }
    Shortcut { sequence: "Ctrl+Right";     onActivated: win.jump(60000, "Ctrl+→") }
    Shortcut { sequence: "Ctrl+Alt+Left";  onActivated: win.jump(-300000, "Ctrl+Alt+←") }
    Shortcut { sequence: "Ctrl+Alt+Right"; onActivated: win.jump(300000, "Ctrl+Alt+→") }
    Shortcut { sequence: "Ctrl+Up";   onActivated: win.changeVolume(5, "Ctrl+↑") }
    Shortcut { sequence: "Ctrl+Down"; onActivated: win.changeVolume(-5, "Ctrl+↓") }
    Shortcut { sequence: "M"; onActivated: { win.player.muted = !win.player.muted; win.act(win.player.muted ? qsTr("Muted") : qsTr("Unmuted"), "M") } }
    Shortcut { sequence: "B"; onActivated: win.cycleTrack("audio") }
    Shortcut { sequence: "V"; onActivated: win.cycleTrack("subtitles") }
    Shortcut { sequence: "G"; onActivated: win.shiftDelay("subtitles", -50, "G") }
    Shortcut { sequence: "H"; onActivated: win.shiftDelay("subtitles", 50, "H") }
    Shortcut { sequence: "J"; onActivated: win.shiftDelay("audio", -50, "J") }
    Shortcut { sequence: "K"; onActivated: win.shiftDelay("audio", 50, "K") }
    Shortcut { sequences: ["+", "Shift++"]; onActivated: win.setRate(win.player.faster(), "+") }
    Shortcut { sequence: "-"; onActivated: win.setRate(win.player.slower(), "-") }
    Shortcut { sequence: "="; onActivated: win.setRate(1, "=") }
    Shortcut { sequence: "A"; onActivated: win.setAspect(win.nextRatio(video.aspectRatio), "A") }
    Shortcut { sequence: "C"; onActivated: win.setCrop(win.nextRatio(video.crop), "C") }
    Shortcut { sequence: "Shift+S"; onActivated: win.takeSnapshot() }
    Shortcut { sequence: "L"; onActivated: win.setLoop(win.player.cycleLoopMode()) }
    Shortcut { sequence: "R"; onActivated: win.toggleShuffle() }
    // VLC's menu shortcuts (Media menu)
    Shortcut { sequence: StandardKey.Open; onActivated: win.openFile() }
    Shortcut { sequence: "Ctrl+F"; onActivated: win.openFolder() }
    Shortcut { sequence: "Ctrl+N"; onActivated: win.openNetwork() }
    Shortcut { sequence: "Ctrl+C"; onActivated: win.openCapture() }
    Shortcut { sequence: "Ctrl+V"; onActivated: win.openClipboard() }
    Shortcut { sequence: "Ctrl+R"; onActivated: win.openConvert() }
    Shortcut { sequence: "Ctrl+S"; onActivated: win.openStream() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }
    // Keyboard access to the right-click menu
    Shortcut { sequences: ["Menu", "Shift+F10"]; onActivated: contextMenu.popup(win.contentItem, win.width / 2 - 135, win.height / 3) }
    // VLCx additions (guardrails/04, "VLCx additions")
    Shortcut { sequence: "Left";  onActivated: win.jump(-10000, "←") }
    Shortcut { sequence: "Right"; onActivated: win.jump(10000, "→") }
    Shortcut { sequence: "Ctrl+\\"; onActivated: win.toggleHideUi() }
    Shortcut { sequence: "Ctrl+B"; onActivated: win.act(qsTr("Quick bookmarks — coming soon"), "Ctrl+B") }
}
