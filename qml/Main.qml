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
    // Right-hand panel beside the video: "" | "sidebar" (Ctrl+E) | "queue" | "folder" (compact library)
    property string rightPanel: ""
    readonly property bool sidebarOpen: rightPanel === "sidebar"
    property bool libraryOpen: false     // Ctrl+L (brief §6)
    property string activePreset: ""
    property string presetAppliedFor: "" // URL the folder preset was last applied to
    property bool pointerActive: true    // the mouse moved recently
    readonly property bool chromeVisible: !uiHidden
        && (!player.playing || pointerActive || topBar.hovered || controlBar.hovered || controlBar.popupOpen || moreMenu.opened || rightPanel !== "" || libraryOpen || resumePrompt.visible)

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
        case "queue": rightPanel = "queue"; break
        case "folder": rightPanel = "folder"; break
        case "library": openLibrary("home"); break
        default:
            if (String(name).startsWith("library:")) { openLibrary(String(name).substring(8)); break }
            controlBar.toggleTracks(String(name))
            break
        case "library-videos": openLibrary("videos"); break
        case "library-recent": openLibrary("recent"); break
        case "library-playlists": openLibrary("playlists"); break
        case "library-network": openLibrary("network"); break
        }
    }

    // ---- Actions shared by menus, hotkeys and buttons ------------------------------------------
    function openSidebar(tab) {
        if (tab) sidebar.tab = tab
        rightPanel = "sidebar"
    }
    function toggleSidebar() { togglePanel("sidebar") }
    function togglePanel(name) { rightPanel = rightPanel === name ? "" : name }

    // ---- Library (brief §6) -----------------------------------------------------------------------
    function openLibrary(location) {
        if (location) libraryView.go(location)
        libraryOpen = true
    }
    function closeLibrary() { libraryOpen = false }
    function toggleLibrary() { libraryOpen = !libraryOpen }
    function isGroup(item) { return item.type !== "media" }   // folder, album, artist, genre
    function groupUrls(item) { return library.mediaUrlsUnder(item.location || item.path) }
    // Play one item of a list and queue the rest of the list after it, so the next episode follows.
    function playItems(items, index, stayInPanel) {
        const media = items.filter(i => i.type === "media")
        const start = media.indexOf(items[index])
        if (media.length === 0) return
        player.playList(media.map(i => i.url), Math.max(0, start))
        if (!stayInPanel) closeLibrary()
    }
    function playFolder(path) {
        const urls = library.mediaUrlsUnder(path)
        if (urls.length === 0) { act(qsTr("No audio or video in this folder"), ""); return }
        player.playList(urls, 0)
        closeLibrary()
    }
    function queueItem(item, next) {
        const urls = isGroup(item) ? groupUrls(item) : [item.url]
        if (urls.length === 0) return
        if (next) player.playNext(urls); else player.enqueue(urls)
        act(next ? qsTr("Playing next: %1").arg(item.name || AppUtils.fileName(urls[0]))
                 : qsTr("Added to the queue: %1").arg(item.name || qsTr("%n item(s)", "", urls.length)), "")
    }
    function addToPlaylist(id, item) {
        const urls = isGroup(item) ? groupUrls(item) : [item.url]
        library.addToPlaylist(id, urls)
        act(qsTr("Added to the playlist"), "")
    }
    function newPlaylist(items) {
        let urls = []
        for (const it of items)
            urls = urls.concat(isGroup(it) ? groupUrls(it) : [it.url])
        newPlaylistDialog.urls = urls
        newPlaylistDialog.open()
    }
    // --add-to-library
    function addLibraryRoot(path, kind) { library.addRoot(AppUtils.localFileUrl(String(path)), String(kind)) }
    function addLibraryFolder(kind) {
        libraryFolderDialog.kind = kind
        libraryFolderDialog.open()
    }
    // "Continue from 12:34?" when an item was left part-way (once per item).
    function offerResume() {
        resumePrompt.hide()
        const at = library.resumePosition(player.currentUrl)
        if (at > 0)
            resumePrompt.show(at, player.formatTime(at))
    }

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
        width: win.width - (win.rightPanel !== "" ? sidebar.width : 0)

        // ---- Video ------------------------------------------------------------------------------
        VideoSurface {
            id: video
            anchors { left: parent.left; top: parent.top; right: parent.right; bottom: parent.bottom }
            player: win.player
        }

        // The library covers the stage between the bars; the video shrinks to a mini player.
        LibraryView {
            id: libraryView
            visible: win.libraryOpen
            anchors { left: parent.left; right: parent.right; top: topBar.bottom; bottom: controlBar.top }
            z: 2      // above the video's click area
            library: library
            app: win
        }
        Rectangle {  // mini player frame: click to go back to the video
            id: mini
            visible: win.libraryOpen && win.player.hasMedia && video.hasFrame
            anchors { right: parent.right; bottom: controlBar.top; margins: 16 }
            width: 320
            height: 180
            radius: Theme.radiusMd
            color: Theme.video
            border.color: Theme.border
            z: 4
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: win.closeLibrary()
                ToolTip.visible: containsMouse
                ToolTip.text: qsTr("Back to the video")
                hoverEnabled: true
            }
        }
        states: State {
            when: mini.visible
            AnchorChanges { target: video; anchors.left: undefined; anchors.top: undefined; anchors.right: mini.right; anchors.bottom: mini.bottom }
            PropertyChanges { target: video; width: mini.width - 4; height: mini.height - 4; anchors.rightMargin: 2; anchors.bottomMargin: 2; z: 5 }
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
            visible: !win.libraryOpen && (!win.player.hasMedia || (win.player.errorString.length > 0 && !video.hasFrame))
            errorText: win.player.errorString
            onOpenRequested: fileDialog.open()
        }

        // Audio (no picture): cover art, title, artist (brief §6).
        NowPlaying {
            anchors { left: parent.left; right: parent.right; top: topBar.bottom; bottom: controlBar.top }
            visible: !win.libraryOpen && win.player.hasMedia && !video.hasFrame && win.player.errorString.length === 0
            player: win.player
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
            libraryOpen: win.libraryOpen
            folderActive: win.rightPanel === "folder"
            onLibraryClicked: win.toggleLibrary()
            onTitleClicked: { win.closeLibrary(); win.togglePanel("folder") }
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
            queueActive: win.rightPanel === "queue"
            onQueueRequested: win.togglePanel("queue")
        }

        ResumePrompt {
            id: resumePrompt
            anchors { left: parent.left; bottom: controlBar.top; leftMargin: 12; bottomMargin: 10 }
            z: 5
            onResume: win.player.jump(position - win.player.time)
        }

        Osd {
            id: osd
            z: 6
            anchors.horizontalCenter: parent.horizontalCenter
            y: topBar.visible ? topBar.height + 16 : 16
        }
    }

    MediaSidebar {
        id: sidebar
        visible: win.rightPanel === "sidebar"
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
        width: Math.max(340, Math.min(420, win.width * 0.34))
        player: win.player
        surface: video
        presets: presets
        app: win
        onCloseRequested: win.rightPanel = ""
    }
    QueuePanel {
        visible: win.rightPanel === "queue"
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
        width: sidebar.width
        player: win.player
        queue: queueModel
        library: library
        app: win
        onCloseRequested: win.rightPanel = ""
    }
    FolderPanel {
        visible: win.rightPanel === "folder"
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
        width: sidebar.width
        player: win.player
        library: library
        app: win
        onCloseRequested: win.rightPanel = ""
    }

    // ---- Library and queue (brief §6) --------------------------------------------------------------
    Library { id: library; player: win.player }
    NetworkBrowser { id: networkBrowser }
    readonly property alias network: networkBrowser   // used by Library → Network
    QueueModel { id: queueModel; player: win.player }
    NewPlaylistDialog {
        id: newPlaylistDialog
        library: library
        onCreated: (id, name) => win.act(qsTr("Playlist “%1” created").arg(name), "")
    }
    FolderDialog {
        id: libraryFolderDialog
        property string kind: "video"
        title: kind === "music" ? qsTr("Add a music folder") : qsTr("Add a video folder")
        onAccepted: {
            if (library.addRoot(selectedFolder, kind))
                win.act(qsTr("Added %1 to the library").arg(AppUtils.fileName(selectedFolder)), "")
        }
    }
    // Nothing to play at start: open the library's Home instead of a blank screen (brief §6).
    Component.onCompleted: Qt.callLater(() => {
        library.rescan()
        if (!win.player.hasMedia) win.openLibrary("home")
    })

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
        function onMediaChanged() {
            Qt.callLater(win.applyFolderPreset)
            Qt.callLater(win.offerResume)
        }
        // Opening something (file dialog, drop, network, command line…) shows the player; an episode
        // advancing while you browse the library does not.
        function onQueueReplaced() { win.closeLibrary() }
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
    // Esc steps back one layer: track popup → library → right panel → fullscreen.
    // (The track popup never takes keyboard focus, so it can't see Esc itself.)
    Shortcut { sequence: "Esc"; enabled: win.fullscreen || win.rightPanel !== "" || win.libraryOpen || controlBar.popupOpen
               onActivated: {
                   if (controlBar.popupOpen) controlBar.closePopups()
                   else if (win.libraryOpen && win.player.hasMedia) win.closeLibrary()
                   else if (win.rightPanel !== "") win.rightPanel = ""
                   else if (win.fullscreen) win.showNormal()
               } }
    Shortcut { sequence: "Ctrl+L"; onActivated: win.toggleLibrary() }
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
