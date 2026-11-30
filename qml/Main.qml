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
    // VLCx's own title bar (brief §2, "Player.png"): the top bar is the frame. Settings → Interface.
    readonly property bool ownFrame: cfg.interface_ownTitleBar !== false
    flags: ownFrame ? (Qt.Window | Qt.FramelessWindowHint) : Qt.Window
    readonly property bool maximized: visibility === Window.Maximized
    function toggleMaximized() { if (maximized) showNormal(); else showMaximized() }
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
    // On-screen message, naming the key unless Settings → Interface says not to.
    function act(message, shortcut) {
        if (!cfg.interface_osd) return
        osd.show(message, cfg.interface_osdKeys ? shortcut : "")
    }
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

    // ---- Bookmarks and chapters (brief §8) -------------------------------------------------------
    // Bookmarks of what is playing, kept in the library database: [{ id, time, name }].
    readonly property var bookmarks: (library.bookmarkRevision >= 0 ? player.hasMedia ? library.bookmarks(player.currentUrl) : [] : [])
    function addBookmark() {
        if (!player.hasMedia) return
        const id = library.addBookmark(player.currentUrl, player.time, "")
        const added = bookmarks.find(b => b.id === id)
        act(qsTr("%1 added at %2").arg(added ? added.name : qsTr("Bookmark")).arg(player.formatTime(player.time)), keyOf("bookmark"))
    }
    function renameBookmark(id, name) { library.renameBookmark(id, name) }
    function removeBookmark(id) { library.removeBookmark(id) }
    function stepChapter(forward) {
        if (!player.hasMedia) return
        const key = keyOf(forward ? "chapter-next" : "chapter-prev")
        if (player.chapters.length === 0) { act(qsTr("This item has no chapters"), key); return }
        const name = forward ? player.nextChapter() : player.previousChapter()
        act(name ? qsTr("Chapter: %1").arg(name) : qsTr("Already in the last chapter"), key)
    }
    // The sound waveform on the seek bar (Settings → Interface → Seek bar).
    readonly property bool isAudio: player.hasMedia && player.mediaKind(player.currentUrl.toString()) === "audio"
    readonly property bool waveOnBar: cfg.interface_waveform === "always" || (cfg.interface_waveform === "music" && isAudio)
    function togglePanel(name) { rightPanel = rightPanel === name ? "" : name }

    // ---- Library (brief §6) -----------------------------------------------------------------------
    function openLibrary(location) {
        if (location) libraryView.go(location)
        libraryOpen = true
    }
    function closeLibrary() { libraryOpen = false }
    function toggleLibrary() { libraryOpen = !libraryOpen }
    property bool keepLibraryOnce: false   // the next queue replacement comes from the library: stay there
    function isGroup(item) { return item.type !== "media" }   // folder, album, artist, genre
    function groupUrls(item) { return library.mediaUrlsUnder(item.location || item.path) }
    // Play one item of a list and queue the rest of the list after it, so the next episode follows.
    function playItems(items, index, stayInPanel) {
        const media = items.filter(i => i.type === "media")
        const start = media.indexOf(items[index])
        if (media.length === 0) return
        // Music plays on while you browse (the strip shows it); video takes the window.
        const music = media[Math.max(0, start)].kind === "audio"
        keepLibraryOnce = music && !stayInPanel
        player.playList(media.map(i => i.url), Math.max(0, start))
        player.setQueueAlbums(media.map(i => i.album || ""))   // for "repeat album"
        if (!stayInPanel && !music) closeLibrary()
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
    // Settings → Playback: ask, always continue, or always start over.
    function offerResume() {
        resumePrompt.hide()
        const at = library.resumePosition(player.currentUrl)
        if (at <= 0 || cfg.playback_resume === "never") return
        if (cfg.playback_resume === "always") {
            resumeTimer.position = at
            resumeTimer.restart()
        } else {
            resumePrompt.show(at, player.formatTime(at))
        }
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
        act(mode === "all" ? qsTr("Repeat playlist") : mode === "album" ? qsTr("Repeat album")
            : mode === "one" ? qsTr("Repeat song") : qsTr("Repeat off"), keyOf("loop"))
    }
    // Mouse wheel over the video or the top and bottom bars (Settings → Controls → Mouse wheel).
    function wheelAction(up) {
        if (cfg.controls_wheel === "volume")
            changeVolume(up ? cfg.controls_volumeStep : -cfg.controls_volumeStep, qsTr("Wheel"))
        else if (cfg.controls_wheel === "seek")
            jump((up ? 1 : -1) * cfg.controls_jumpShort * 1000, qsTr("Wheel"))
    }
    function toggleShuffle() {
        player.shuffle = !player.shuffle
        act(player.shuffle ? qsTr("Shuffle on") : qsTr("Shuffle off"), keyOf("random"))
    }
    // Screenshots: the video picture only, at its full size, as it's shown (aspect, crop, rotation),
    // never the pointer or the controls. Settings → Video → Screenshots chooses the folder.
    property string lastScreenshot: ""
    function takeSnapshot() {
        const dir = cfg.video_snapshotDir || AppUtils.snapshotDirectory()
        const file = video.saveSnapshot(dir, cfg.video_snapshotFormat)
        act(file.length > 0 ? qsTr("Screenshot saved: %1").arg(AppUtils.fileName(AppUtils.localFileUrl(file)))
                           : qsTr("No picture to save"), keyOf("snapshot"))
        lastScreenshot = file
    }
    function cycleTrack(kind) {
        if (!player.hasMedia) return
        if (kind === "audio") {
            const name = player.cycleAudioTrack()
            act(qsTr("Audio track: %1").arg(name || qsTr("none")), keyOf("audio-track"))
        } else {
            const name = player.cycleSubtitleTrack()
            act(qsTr("Subtitles: %1").arg(name || qsTr("none")), keyOf("subtitle-track"))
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
            anchors { left: parent.left; right: parent.right; top: topBar.bottom; bottom: nowStrip.visible ? nowStrip.top : controlBar.top }
            z: 2      // above the video's click area
            library: library
            app: win
        }
        Rectangle {  // mini player frame: click to go back to the video
            id: mini
            visible: win.libraryOpen && win.player.hasMedia && video.hasFrame && win.cfg.interface_miniPlayer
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
            // The pointer hides with the controls (and comes back with them on the next move).
            cursorShape: !win.chromeVisible ? Qt.BlankCursor : Qt.ArrowCursor
            onPositionChanged: win.poke()
            onClicked: (mouse) => { if (mouse.button === Qt.RightButton) contextMenu.popup() }
            onDoubleClicked: (mouse) => { if (mouse.button === Qt.LeftButton && win.cfg.controls_doubleClick) win.toggleFullscreen() }
            onWheel: (w) => {
                // Only over the video itself: a list (library, queue, sidebar) that has reached its end
                // passes the wheel down to here, and that must not change the volume.
                if (win.libraryOpen) return
                if (win.rightPanel !== "" && w.x > width - sidebar.width) return
                win.wheelAction(w.angleDelta.y > 0)
            }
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
            onBackRequested: win.openLibrary("")
            fallbackArt: win.spotifyArt
            scene: win.scene
            level: win.musicLevel
            fire: win.cfg.interface_blueFire === true
            onSceneChosen: (scene) => AppSettings.set("interface_scene", scene)
            onFireToggled: (on) => AppSettings.set("interface_blueFire", on)
        }
        // Music playing while you browse: what's on, without leaving the library.
        NowPlayingStrip {
            id: nowStrip
            objectName: "nowPlayingStrip"
            anchors { left: parent.left; right: parent.right; bottom: controlBar.top }
            z: 3
            visible: win.libraryOpen && win.isAudio
            player: win.player
            library: library
            onExpandRequested: win.closeLibrary()
            fallbackArt: win.spotifyArt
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
            windowControls: win.ownFrame
            maximized: win.maximized
            onMinimizeClicked: win.showMinimized()
            onMaximizeClicked: win.toggleMaximized()
            onCloseClicked: win.close()
            onWheelTurned: (up) => win.wheelAction(up)
        }

        // Blue fire along the bottom bar (Settings → Interface → Music), behind its controls.
        BlueFire {
            id: blueFire
            objectName: "blueFire"
            anchors { left: controlBar.left; right: controlBar.right; bottom: controlBar.bottom }
            height: controlBar.height + 64
            z: 4
            visible: win.fireOn && controlBar.visible
            running: visible && win.player.playing
            level: win.musicLevel
            opacity: controlBar.opacity * 0.9   // the bar's text stays readable over the flames
        }
        ControlBar {
            id: controlBar
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            z: 5          // above the blue fire and the now-playing strip
            seeThrough: win.fireOn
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
            seekPreview: seekPreview
            onLoopRequested: (mode) => win.setLoop(mode)
            onWheelTurned: (up) => win.wheelAction(up)
            onShuffleRequested: win.toggleShuffle()
            bookmarks: win.bookmarks
            waveform: waveform
            showWave: win.waveOnBar
        }

        ResumePrompt {
            id: resumePrompt
            anchors { left: parent.left; bottom: nowStrip.visible ? nowStrip.top : controlBar.top; leftMargin: 12; bottomMargin: 10 }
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
    readonly property alias mediaLibrary: library        // for components that get `app` (Spotify dialog)
    // Spotify import (phase 8): read-only, off until you connect.
    SpotifyAccount { id: spotifyAccount; library: library }
    readonly property alias spotify: spotifyAccount
    // A song without its own cover: Spotify's album picture when a Spotify track matched it.
    readonly property string spotifyArt: isAudio && library.musicRevision >= 0
        ? spotifyAccount.imageSource(library.spotifyArtFor(AppUtils.localPath(player.currentUrl))) : ""
    SpotifyDialog { id: spotifyDialog; app: win }
    function openSpotify() { spotifyDialog.open() }
    // "Choose the file…" for a Spotify track that wasn't found: link it to a file you have.
    FileDialog {
        id: linkFileDialog
        property string playlistId: ""
        property int pos: -1
        title: qsTr("Choose the file for this song")
        nameFilters: [qsTr("Music (*.mp3 *.flac *.ogg *.opus *.m4a *.aac *.wav *.wma *.aiff *.ape *.mka)"), qsTr("All files (*)")]
        onAccepted: {
            library.linkSpotifyTrack(playlistId, pos, AppUtils.localPath(selectedFile))
            win.act(qsTr("Linked: %1").arg(AppUtils.fileName(selectedFile)), "")
        }
    }
    // Playlist tiles (Music → Playlists): rename and cover.
    RenameDialog {
        id: renameDialog
        property var target: ({})
        onRenamed: (name) => {
            if (target.kind === "spotify") library.renameSpotifyPlaylist(target.id, name)
            else library.renamePlaylist(target.id, name)
        }
    }
    function renamePlaylistTile(target) {
        renameDialog.target = target
        renameDialog.name = target.name
        renameDialog.allowEmpty = target.kind === "spotify"
        renameDialog.hint = target.kind === "spotify" ? qsTr("Your name stays when you sync. Leave it empty to use Spotify's name (“%1”).").arg(target.spotifyName || "") : ""
        renameDialog.open()
    }
    CoverDialog { id: coverDialog; app: win }
    FileDialog {
        id: coverFileDialog
        property var target: ({})
        title: qsTr("Choose a cover picture")
        nameFilters: [qsTr("Pictures (*.jpg *.jpeg *.png *.webp *.bmp *.gif)")]
        onAccepted: {
            const path = AppUtils.localPath(selectedFile)
            if (target.kind === "spotify") library.setSpotifyPlaylistCover(target.id, path)
            else library.setPlaylistCover(target.id, path)
        }
    }
    function choosePlaylistCover(target) { coverDialog.target = target; coverDialog.open() }
    function pickCoverFile(target) { coverFileDialog.target = target; coverFileDialog.open() }
    function linkSpotifyFile(playlistId, pos, title) {
        linkFileDialog.playlistId = playlistId
        linkFileDialog.pos = pos
        linkFileDialog.title = qsTr("Choose the file for “%1”").arg(title)
        linkFileDialog.open()
    }
    // On the desktop bus (MPRIS 2 + org.vlcx.VLCx): media keys, the desktop's media panel, playerctl,
    // `vlcx --remote`. Settings → General → Desktop.
    Mpris {
        id: mpris
        player: win.player
        enabled: win.cfg.general_mpris !== false
        exclusive: win.cfg.general_onePlayer !== false
        onPausedForOtherPlayer: (name) => win.act(qsTr("Paused: %1 started playing").arg(name.charAt(0).toUpperCase() + name.slice(1)), "")
        fullscreen: win.fullscreen
        artUrl: win.spotifyArt
        onRaiseRequested: { win.show(); win.raise(); win.requestActivate() }
        onQuitRequested: Qt.quit()
        onFullscreenRequested: (on) => { if (on !== win.fullscreen) win.toggleFullscreen() }
        onCommandRequested: (command) => {
            switch (command) {
            case "volume-up": win.changeVolume(win.cfg.controls_volumeStep, qsTr("Desktop")); break
            case "volume-down": win.changeVolume(-win.cfg.controls_volumeStep, qsTr("Desktop")); break
            case "mute": win.player.muted = !win.player.muted; break
            case "bookmark": win.addBookmark(); break
            case "screenshot": win.takeSnapshot(); break
            }
        }
    }
    // Seek-bar pictures and the sound waveform (phase 6), both made in the background and cached.
    SeekPreview {
        id: seekPreview
        source: win.player.currentUrl
        length: win.player.length
        enabled: win.cfg.interface_seekPreviews === true
    }
    Waveform {
        id: waveform
        source: win.player.currentUrl
        enabled: win.waveOnBar || sidebar.timelineShown || (win.isAudio && (win.scene !== "none" || win.fireOn))
    }
    readonly property string scene: cfg.interface_scene || "aurora"
    readonly property bool fireOn: cfg.interface_blueFire === true && isAudio
    // The music's loudness right now, for the aurora: the waveform at the playing position, read ~20
    // times a second (the position is estimated between libVLC's time reports, so it keeps up with the beat).
    property real musicLevel: 0
    property real lastTimeMs: 0
    property real lastTimeAt: 0
    Connections { target: win.player; function onTimeChanged() { win.lastTimeMs = win.player.time; win.lastTimeAt = Date.now() } }
    Timer {
        interval: 50
        repeat: true
        running: win.isAudio && win.player.playing && ((win.scene !== "none" && !win.libraryOpen) || win.fireOn)
        onTriggered: {
            const t = win.lastTimeMs + (Date.now() - win.lastTimeAt) * win.player.rate
            if (waveform.ready)
                win.musicLevel = waveform.range(t - 40, t + 60, 1)[0]
            else   // not analysed yet: breathe gently
                win.musicLevel = 0.3 + 0.12 * Math.sin(Date.now() / 900)
        }
    }
    readonly property alias waveformData: waveform   // the subtitle timeline draws it too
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
    // ---- Settings (brief §9) --------------------------------------------------------------------
    SettingsWindow { id: settingsWindow; app: win; player: win.player; library: library }
    ShortcutsDialog { id: shortcutsDialog }
    function openSettings(category) {
        if (category) settingsWindow.category = category
        settingsWindow.open()
    }
    function openShortcuts() { shortcutsDialog.open() }

    // Theme: Dark / Light / System (follows the desktop's palette), accent colour.
    SystemPalette { id: systemPalette }
    Binding { target: Theme; property: "mode"
              value: win.cfg.general_theme === "system" ? (systemPalette.window.hslLightness < 0.5 ? "dark" : "light") : win.cfg.general_theme }
    Binding { target: Theme; property: "accentName"; value: win.cfg.general_accent }
    Binding { target: Theme; property: "hideDelay"; value: win.cfg.interface_hideDelay * 1000 }
    // Engine and per-item options, queue and privacy switches.
    Binding { target: win.player; property: "engineOptions"; value: AppSettings.engineArguments }
    Binding { target: win.player; property: "mediaOptions"; value: AppSettings.mediaOptions }
    Binding { target: win.player; property: "autoAdvance"; value: win.cfg.playback_autoAdvance }
    Binding { target: win.player; property: "folderQueue"; value: win.cfg.playback_folderQueue }
    Binding { target: win.player; property: "rememberRecent"; value: win.cfg.privacy_recent }
    Binding { target: win.player; property: "logLevel"; value: win.cfg.general_logDetail }
    Binding { target: win.player; property: "logFile"; value: win.cfg.general_log ? win.cfg.general_logFile : "" }
    Binding { target: library; property: "historyEnabled"; value: win.cfg.privacy_history }
    Binding { target: library; property: "thumbnailsEnabled"; value: win.cfg.library_thumbnails }
    Binding { target: library; property: "watchEnabled"; value: win.cfg.library_watch }
    // Settings that set a starting point the sidebar can still change: applied when they change.
    Connections {
        target: AppSettings
        function onChanged(key) {
            switch (key) {
            case "audio_language": win.player.preferredAudioLanguage = win.cfg.audio_language; break
            case "subtitles_language": win.player.preferredSubtitleLanguage = win.cfg.subtitles_language; break
            case "video_deinterlace": win.player.deinterlace = win.cfg.video_deinterlace; break
            case "video_fill": video.fill = win.cfg.video_fill; break
            }
        }
    }
    // The subtitle style set in the sidebar is kept for next time.
    Connections {
        target: win.player
        function onSubtitleStyleChanged() { AppSettings.set("state_subtitleStyle", win.player.subtitleStyle) }
    }
    Timer {   // "Always continue": jump once the item is playing
        id: resumeTimer
        property real position: 0
        interval: 400
        onTriggered: if (win.player.playing) win.player.jump(position - win.player.time); else restart()
    }
    onVisibilityChanged: (state) => {
        if (state === Window.Minimized && cfg.interface_pauseOnMinimize && player.playing) player.pause()
    }
    onClosing: {
        if (cfg.general_rememberWindow && visibility === Window.Windowed)
            AppSettings.set("state_window", { x: x, y: y, width: width, height: height })
    }

    // Start-up: apply starting values, then show the library, an empty player or the last item.
    Component.onCompleted: {
        const geo = cfg.state_window
        if (cfg.general_rememberWindow && geo && geo.width >= minimumWidth && geo.height >= minimumHeight) {
            x = geo.x; y = geo.y; width = geo.width; height = geo.height
        }
        player.volume = cfg.audio_volume
        player.loopMode = cfg.playback_loop
        player.preferredAudioLanguage = cfg.audio_language
        player.preferredSubtitleLanguage = cfg.subtitles_language
        player.deinterlace = cfg.video_deinterlace
        video.fill = cfg.video_fill
        if (cfg.state_subtitleStyle && Object.keys(cfg.state_subtitleStyle).length > 0)
            player.setSubtitleStyle(cfg.state_subtitleStyle)
        Qt.callLater(() => {
            if (cfg.library_rescanOnStart) library.rescan()
            if (win.player.hasMedia) return
            if (cfg.general_startup === "library") win.openLibrary("home")
            else if (cfg.general_startup === "resume") {
                const last = library.history(1)
                if (last.length > 0) { player.openUrls([last[0].url]); pauseOnStart.armed = true }
            }
        })
    }
    Connections {
        id: pauseOnStart
        property bool armed: false
        target: win.player
        function onPlayingChanged() { if (pauseOnStart.armed && win.player.playing) { pauseOnStart.armed = false; win.player.pause() } }
        function onMediaChanged() { if (win.cfg.interface_fullscreenOnStart && !win.fullscreen) win.showFullScreen() }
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
        function onMediaChanged() {
            Qt.callLater(win.applyFolderPreset)
            Qt.callLater(win.offerResume)
        }
        // Opening something (file dialog, drop, network, command line…) shows the player; an episode
        // advancing while you browse the library does not.
        // Music started from the library itself stays in the library (the now-playing strip shows it).
        function onQueueReplaced() {
            if (win.keepLibraryOnce) win.keepLibraryOnce = false
            else win.closeLibrary()
        }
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
    // Resize grips and hairline border for VLCx's own frame (windowed only).
    WindowEdges { active: win.ownFrame && win.visibility === Window.Windowed }

    // ---- Hotkeys: VLC's keys by default, remappable in Settings → Controls (F1) -------------------
    readonly property var hk: Hotkeys.keys
    function keyOf(id) { return Hotkeys.label(id) }
    readonly property var cfg: AppSettings.values
    function jumpBy(sign, kind, id) { win.jump(sign * cfg["controls_jump" + kind] * 1000, keyOf(id)) }

    Shortcut { sequence: win.hk.play_pause; onActivated: { win.player.togglePause(); win.act(win.player.playing ? qsTr("Pause") : qsTr("Play"), win.keyOf("play-pause")) } }
    Shortcut { sequence: win.hk.stop; onActivated: { win.player.stop(); win.act(qsTr("Stop"), win.keyOf("stop")) } }
    Shortcut { sequence: win.hk.next; onActivated: { win.player.next(); win.act(qsTr("Next"), win.keyOf("next")) } }
    Shortcut { sequence: win.hk.prev; onActivated: { win.player.previous(); win.act(qsTr("Previous"), win.keyOf("prev")) } }
    Shortcut { sequence: win.hk.fullscreen; onActivated: win.toggleFullscreen() }
    // Esc steps back one layer: track popup → library → right panel → fullscreen. (Fixed, not remappable.)
    Shortcut { sequence: "Esc"; enabled: win.fullscreen || win.rightPanel !== "" || win.libraryOpen || controlBar.popupOpen || win.isAudio
               onActivated: {
                   if (controlBar.popupOpen) controlBar.closePopups()
                   else if (win.libraryOpen && win.player.hasMedia && !win.isAudio) win.closeLibrary()   // back to the video
                   else if (win.rightPanel !== "") win.rightPanel = ""
                   else if (win.fullscreen) win.showNormal()
                   else if (!win.libraryOpen && win.isAudio) win.openLibrary("")                     // music: back to the library
               } }
    Shortcut { sequence: win.hk.library; onActivated: win.toggleLibrary() }
    Shortcut { sequence: win.hk.sidebar; onActivated: win.toggleSidebar() }
    Shortcut { sequence: win.hk.settings; onActivated: win.openSettings("") }
    Shortcut { sequence: win.hk.shortcuts; onActivated: win.openShortcuts() }
    Shortcut { sequence: win.hk.jump_back; onActivated: win.jumpBy(-1, "Short", "jump-back") }
    Shortcut { sequence: win.hk.jump_forward; onActivated: win.jumpBy(1, "Short", "jump-forward") }
    Shortcut { sequence: win.hk.jump_extrashort_back; onActivated: win.jumpBy(-1, "ExtraShort", "jump-extrashort-back") }
    Shortcut { sequence: win.hk.jump_extrashort_forward; onActivated: win.jumpBy(1, "ExtraShort", "jump-extrashort-forward") }
    Shortcut { sequence: win.hk.jump_short_back; onActivated: win.jumpBy(-1, "Short", "jump-short-back") }
    Shortcut { sequence: win.hk.jump_short_forward; onActivated: win.jumpBy(1, "Short", "jump-short-forward") }
    Shortcut { sequence: win.hk.jump_medium_back; onActivated: win.jumpBy(-1, "Medium", "jump-medium-back") }
    Shortcut { sequence: win.hk.jump_medium_forward; onActivated: win.jumpBy(1, "Medium", "jump-medium-forward") }
    Shortcut { sequence: win.hk.jump_long_back; onActivated: win.jumpBy(-1, "Long", "jump-long-back") }
    Shortcut { sequence: win.hk.jump_long_forward; onActivated: win.jumpBy(1, "Long", "jump-long-forward") }
    Shortcut { sequence: win.hk.vol_up; onActivated: win.changeVolume(win.cfg.controls_volumeStep, win.keyOf("vol-up")) }
    Shortcut { sequence: win.hk.vol_down; onActivated: win.changeVolume(-win.cfg.controls_volumeStep, win.keyOf("vol-down")) }
    // ↑ / ↓ alone (VLCx addition); not while the library is open, where the arrows move through the list.
    Shortcut { sequence: win.hk.vol_up_arrow; enabled: !win.libraryOpen; onActivated: win.changeVolume(win.cfg.controls_volumeStep, win.keyOf("vol-up-arrow")) }
    Shortcut { sequence: win.hk.vol_down_arrow; enabled: !win.libraryOpen; onActivated: win.changeVolume(-win.cfg.controls_volumeStep, win.keyOf("vol-down-arrow")) }
    Shortcut { sequence: win.hk.vol_mute; onActivated: { win.player.muted = !win.player.muted; win.act(win.player.muted ? qsTr("Muted") : qsTr("Unmuted"), win.keyOf("vol-mute")) } }
    Shortcut { sequence: win.hk.audio_track; onActivated: win.cycleTrack("audio") }
    Shortcut { sequence: win.hk.subtitle_track; onActivated: win.cycleTrack("subtitles") }
    Shortcut { sequence: win.hk.subdelay_down; onActivated: win.shiftDelay("subtitles", -50, win.keyOf("subdelay-down")) }
    Shortcut { sequence: win.hk.subdelay_up; onActivated: win.shiftDelay("subtitles", 50, win.keyOf("subdelay-up")) }
    Shortcut { sequence: win.hk.audiodelay_down; onActivated: win.shiftDelay("audio", -50, win.keyOf("audiodelay-down")) }
    Shortcut { sequence: win.hk.audiodelay_up; onActivated: win.shiftDelay("audio", 50, win.keyOf("audiodelay-up")) }
    Shortcut { sequence: win.hk.faster; onActivated: win.setRate(win.player.faster(), win.keyOf("faster")) }
    Shortcut { sequence: "Shift++"; enabled: win.hk.faster === "+"; onActivated: win.setRate(win.player.faster(), "+") }  // "+" on most layouts
    Shortcut { sequence: win.hk.slower; onActivated: win.setRate(win.player.slower(), win.keyOf("slower")) }
    Shortcut { sequence: win.hk.rate_normal; onActivated: win.setRate(1, win.keyOf("rate-normal")) }
    Shortcut { sequence: win.hk.aspect_ratio; onActivated: win.setAspect(win.nextRatio(video.aspectRatio), win.keyOf("aspect-ratio")) }
    Shortcut { sequence: win.hk.crop; onActivated: win.setCrop(win.nextRatio(video.crop), win.keyOf("crop")) }
    Shortcut { sequence: win.hk.snapshot; onActivated: win.takeSnapshot() }
    Shortcut { sequence: win.hk.loop; onActivated: win.setLoop(win.player.cycleLoopMode()) }
    Shortcut { sequence: win.hk.random; onActivated: win.toggleShuffle() }
    Shortcut { sequence: win.hk.open_file; onActivated: win.openFile() }
    Shortcut { sequence: win.hk.open_folder; onActivated: win.openFolder() }
    Shortcut { sequence: win.hk.open_network; onActivated: win.openNetwork() }
    Shortcut { sequence: win.hk.open_capture; onActivated: win.openCapture() }
    Shortcut { sequence: win.hk.open_clipboard; onActivated: win.openClipboard() }
    Shortcut { sequence: win.hk.convert; onActivated: win.openConvert() }
    Shortcut { sequence: win.hk.stream; onActivated: win.openStream() }
    Shortcut { sequence: win.hk.quit; onActivated: Qt.quit() }
    Shortcut { sequence: win.hk.hide_ui; onActivated: win.toggleHideUi() }
    // Keyboard access to the right-click menu (fixed)
    Shortcut { sequences: ["Menu", "Shift+F10"]; onActivated: contextMenu.popup(win.contentItem, win.width / 2 - 135, win.height / 3) }
    Shortcut { sequence: win.hk.bookmark; onActivated: win.addBookmark() }
    Shortcut { sequence: win.hk.chapter_next; onActivated: win.stepChapter(true) }
    Shortcut { sequence: win.hk.chapter_prev; onActivated: win.stepChapter(false) }
}
