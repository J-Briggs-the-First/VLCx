import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// The library (brief §6, "Player-2.png"): navigation on the left (Home, Videos, Music, Network,
// Playlists, Recent, then pins); a header with back/forward, a clickable address bar, item count,
// sort, view mode, search and ⋯; the content below.
Rectangle {
    id: root

    required property Library library
    required property var app
    property string location: "home"
    property var backStack: []
    property var forwardStack: []
    property string sort: "name"
    property string viewMode: "grid"
    property string songViewMode: "list"   // song lists (album, songs, genre) read best as a list
    readonly property bool songList: location === "music:songs" || location === "music:liked" || location.startsWith("music:album:") || location.startsWith("music:genre:")
    readonly property string effectiveView: songList ? songViewMode : viewMode
    property string filter: ""

    readonly property bool isFolderView: location === "videos" || location === "music" || location.startsWith("music:") || location.startsWith("/")
    readonly property bool inMusic: library.sectionOf(location) === "music"
    // Which music tab a location belongs to (brief §6: "songs, albums, artists and genres").
    readonly property string musicTab: location === "music" || location.startsWith("music:album") ? "music:albums"
        : location.startsWith("music:artist") ? "music:artists" : location.startsWith("music:genre") ? "music:genres"
        : location === "music:songs" ? "music:songs" : location === "music:liked" ? "music:liked"
        : location === "music:playlists" || location.startsWith("music:spotify:") ? "music:playlists" : "music:folders"
    readonly property bool musicPlaylists: location === "music:playlists"
    readonly property bool spotifyPlaylist: location.startsWith("music:spotify:")
    // Album, artist and liked pages get a big header (cover, details, Play and Shuffle).
    readonly property bool musicHeader: location.startsWith("music:album:") || location.startsWith("music:artist:") || location === "music:liked"
    readonly property bool isPlaylists: location === "playlists" || location.startsWith("playlist:")
    readonly property bool searching: filter.length > 0 && !isFolderView
    readonly property var items: {
        if (library.revision < 0) return []   // a real dependency (a bare read can be compiled away)
        if (!root.visible) return []           // closed: don't re-read folders while music plays
        if (searching) return library.search(filter)
        if (location === "recent") return library.history(300)
        if (isFolderView) return library.browse(location, sort, filter)
        return []
    }
    readonly property var crumbs: {
        if (library.revision < 0) return []   // a real dependency (a bare read can be compiled away)
        if (isFolderView) return library.breadcrumbs(location)
        const names = { home: qsTr("Home"), network: qsTr("Network"), playlists: qsTr("Playlists"), recent: qsTr("Recent") }
        if (location.startsWith("playlist:")) return [{ name: qsTr("Playlists"), location: "playlists" }, { name: qsTr("Playlist"), location: location }]
        return [{ name: names[location] || location, location: location }]
    }

    function go(loc) {
        if (loc === location) return
        backStack = backStack.concat([location])
        forwardStack = []
        location = loc
        filter = ""
        searchField.text = ""
    }
    function back() {
        if (backStack.length === 0) return
        forwardStack = forwardStack.concat([location])
        location = backStack[backStack.length - 1]
        backStack = backStack.slice(0, -1)
    }
    function forward() {
        if (forwardStack.length === 0) return
        backStack = backStack.concat([location])
        location = forwardStack[forwardStack.length - 1]
        forwardStack = forwardStack.slice(0, -1)
    }

    color: Theme.base

    ItemMenu { id: itemMenu; app: root.app; library: root.library }

    // Mouse back/forward buttons
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.BackButton | Qt.ForwardButton
        onClicked: (m) => m.button === Qt.BackButton ? root.back() : root.forward()
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ---- Navigation -------------------------------------------------------------------------
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 220
            color: Theme.surface

            component NavItem: AbstractButton {
                id: nav
                required property string iconName
                required property string label
                property string target: ""
                readonly property bool current: root.location === target
                    || (target === "playlists" && root.isPlaylists)
                    || (target.length > 0 && (target === "videos" || target === "music") && root.library.sectionOf(root.location) === target)
                Layout.fillWidth: true
                implicitHeight: 36
                hoverEnabled: true
                focusPolicy: Qt.TabFocus
                Accessible.name: label
                onClicked: root.go(target)
                background: Rectangle {
                    radius: Theme.radiusSm
                    color: nav.current ? Theme.raised : (nav.hovered ? Qt.lighter(Theme.surface, 1.25) : "transparent")
                    border.width: nav.visualFocus ? 2 : 0
                    border.color: Theme.accent
                }
                contentItem: RowLayout {
                    spacing: 12
                    Icon { Layout.leftMargin: 8; name: nav.iconName; size: 18; color: nav.current ? Theme.accent : Theme.text; accentColor: Theme.accent }
                    Label { Layout.fillWidth: true; text: nav.label; elide: Text.ElideRight
                            color: nav.current ? Theme.textStrong : Theme.text; font.pixelSize: Theme.fontBody }
                }
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 2
                NavItem { iconName: "home"; label: qsTr("Home"); target: "home" }
                NavItem { iconName: "video"; label: qsTr("Videos"); target: "videos" }
                NavItem { iconName: "music"; label: qsTr("Music"); target: "music" }
                NavItem { iconName: "network"; label: qsTr("Network"); target: "network" }
                NavItem { iconName: "queue"; label: qsTr("Playlists"); target: "playlists" }
                NavItem { iconName: "recent"; label: qsTr("Recent"); target: "recent" }

                Label {
                    Layout.topMargin: 14
                    Layout.leftMargin: 8
                    visible: pinRepeater.count > 0
                    text: qsTr("Pinned")
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontCaption
                }
                Repeater {
                    id: pinRepeater
                    model: root.library.revision >= 0 ? root.library.pins() : []
                    delegate: NavItem {
                        required property var modelData
                        iconName: modelData.kind === "playlist" ? "queue" : modelData.kind === "stream" ? "network" : "pin"
                        label: modelData.label
                        target: modelData.kind === "playlist" ? "playlist:" + modelData.target : modelData.kind === "folder" ? modelData.target : ""
                        onClicked: if (modelData.kind === "stream") { root.app.player.openUrls([modelData.target]); root.app.closeLibrary() }
                    }
                }

                Item { Layout.fillHeight: true }

                Label {
                    Layout.leftMargin: 8
                    visible: root.library.scanning
                    text: qsTr("Scanning folders…")
                    color: Theme.accent
                    font.pixelSize: Theme.fontCaption
                }
                NavItem {
                    iconName: "plus"
                    label: qsTr("Add folder")
                    onClicked: addMenu.popup(this, 0, -addMenu.implicitHeight)
                    VMenu {
                        id: addMenu
                        VMenuItem { text: qsTr("Add a video folder…"); iconName: "video"; onTriggered: root.app.addLibraryFolder("video") }
                        VMenuItem { text: qsTr("Add a music folder…"); iconName: "music"; onTriggered: root.app.addLibraryFolder("music") }
                    }
                }
            }
        }

        // ---- Header + content ----------------------------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            RowLayout {
                Layout.fillWidth: true
                Layout.margins: 12
                Layout.bottomMargin: 8
                spacing: 6

                IconButton { iconName: "back"; tip: qsTr("Back"); enabled: root.backStack.length > 0; onClicked: root.back() }
                IconButton { iconName: "forward"; tip: qsTr("Forward"); enabled: root.forwardStack.length > 0; onClicked: root.forward() }

                // Address bar: each part opens that level ("Videos ▸ Shows ▸ The Wand ▸ S01")
                Flickable {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 32
                    Layout.leftMargin: 8
                    contentWidth: crumbRow.implicitWidth
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    Row {
                        id: crumbRow
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 4
                        Repeater {
                            model: root.searching ? [{ name: qsTr("Search: “%1”").arg(root.filter), location: root.location }] : root.crumbs
                            delegate: Row {
                                required property var modelData
                                required property int index
                                spacing: 4
                                Icon {
                                    visible: index > 0
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: "chevron"; size: 12; color: Theme.textMuted
                                }
                                AbstractButton {
                                    id: crumb
                                    readonly property bool last: index === (root.searching ? 0 : root.crumbs.length - 1)
                                    hoverEnabled: true
                                    focusPolicy: Qt.TabFocus
                                    onClicked: root.go(modelData.location)
                                    contentItem: Label {
                                        text: modelData.name
                                        color: crumb.last ? Theme.textStrong : (crumb.hovered ? Theme.textStrong : Theme.text)
                                        font.pixelSize: Theme.fontHeader
                                        font.weight: crumb.last ? Font.DemiBold : Font.Normal
                                    }
                                    background: Item {}
                                }
                            }
                        }
                    }
                }

                Label {
                    // (the playlist pages count their own way)
                    visible: (root.isFolderView || root.location === "recent" || root.searching) && !root.musicPlaylists && !root.spotifyPlaylist
                    text: qsTr("%n item(s)", "", root.items.length)
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontBody
                }
                IconButton {
                    visible: root.isFolderView
                    iconName: "sort"
                    tip: qsTr("Sort")
                    onClicked: sortMenu.popup(this, 0, height)
                    ChoiceMenu {
                        id: sortMenu
                        title: qsTr("Sort")
                        model: [
                            { id: "name", name: qsTr("Name") }, { id: "added", name: qsTr("Recently added") },
                            { id: "recent", name: qsTr("Recently played") }, { id: "duration", name: qsTr("Longest first") },
                            { id: "unwatched", name: qsTr("Unwatched first") }, { id: "watched", name: qsTr("Watched first") }
                        ]
                        currentValue: root.sort
                        onChosen: (v) => root.sort = v
                    }
                }
                IconButton {
                    visible: root.isFolderView || root.location === "recent" || root.searching || root.location.startsWith("playlist:")
                    iconName: root.effectiveView === "grid" ? "list" : "grid"
                    tip: root.effectiveView === "grid" ? qsTr("List view") : qsTr("Grid view")
                    onClicked: {
                        const next = root.effectiveView === "grid" ? "list" : "grid"
                        if (root.songList) root.songViewMode = next; else root.viewMode = next
                    }
                }
                VTextField {
                    id: searchField
                    implicitWidth: 220
                    implicitHeight: 32
                    leftPadding: 32
                    placeholderText: root.isFolderView ? qsTr("Filter this folder") : qsTr("Search the library")
                    onTextChanged: root.filter = text.trim()
                    Keys.onEscapePressed: { text = ""; focus = false }
                    Icon { anchors.verticalCenter: parent.verticalCenter; x: 10; name: "search"; size: 14; color: Theme.textMuted }
                }
                IconButton {
                    iconName: "more"
                    tip: qsTr("More")
                    onClicked: moreMenu.popup(this, 0, height)
                    VMenu {
                        id: moreMenu
                        VMenuItem { text: qsTr("Play all"); iconName: "play"; enabled: root.isFolderView && root.location !== "videos"
                                    onTriggered: root.app.playFolder(root.location) }
                        VMenuItem { text: qsTr("Add all to queue"); iconName: "addQueue"; enabled: root.isFolderView && root.location !== "videos"
                                    onTriggered: root.app.queueItem({ type: "folder", path: root.location, location: root.location }, false) }
                        VMenuItem {
                            readonly property bool pinned: root.library.revision >= 0 && root.library.isPinned("folder", root.location)
                            enabled: root.location.startsWith("/")
                            text: pinned ? qsTr("Unpin this folder") : qsTr("Pin this folder")
                            iconName: "pin"
                            onTriggered: pinned ? root.library.unpin("folder", root.location)
                                                : root.library.pin("folder", root.location, root.crumbs[root.crumbs.length - 1].name)
                        }
                        VMenuSeparator {}
                        VMenuItem { text: qsTr("Add a video folder…"); iconName: "video"; onTriggered: root.app.addLibraryFolder("video") }
                        VMenuItem { text: qsTr("Add a music folder…"); iconName: "music"; onTriggered: root.app.addLibraryFolder("music") }
                        VMenuItem { text: qsTr("Rescan folders"); iconName: "recent"; enabled: !root.library.scanning; onTriggered: root.library.rescan() }
                        ChoiceMenu {
                            title: qsTr("Remove a folder")
                            iconName: "close"
                            model: root.library.revision >= 0 ? root.library.roots : []
                            valueRole: "path"
                            textRole: "path"
                            emptyText: qsTr("No folders")
                            onChosen: (p) => root.library.removeRoot(p)
                        }
                        VMenuSeparator {}
                        VMenuItem { text: qsTr("Clear history"); iconName: "close"; enabled: root.location === "recent"; onTriggered: root.library.clearHistory() }
                    }
                }
            }
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.border }

            // Music tabs
            ChipGroup {
                Layout.fillWidth: false
                Layout.preferredWidth: 680
                Layout.leftMargin: 20
                Layout.topMargin: 12
                visible: root.inMusic && !root.searching
                columns: 7
                model: [
                    { value: "music:albums", label: qsTr("Albums") }, { value: "music:artists", label: qsTr("Artists") },
                    { value: "music:songs", label: qsTr("Songs") }, { value: "music:playlists", label: qsTr("Playlists") },
                    { value: "music:liked", label: qsTr("Liked") }, { value: "music:genres", label: qsTr("Genres") },
                    { value: "music:folders", label: qsTr("Folders") }
                ]
                current: root.musicTab
                onPicked: (v) => root.go(v)
            }

            MusicHeader {
                Layout.fillWidth: true
                visible: root.musicHeader && !root.searching
                library: root.library
                app: root.app
                location: root.location
                items: root.items
            }

            Loader {
                Layout.fillWidth: true
                Layout.fillHeight: true
                sourceComponent: root.musicPlaylists && !root.searching ? musicPlaylistsPage
                               : root.spotifyPlaylist && !root.searching ? spotifyPage
                               : root.searching || root.isFolderView || root.location === "recent" ? browse
                               : root.location === "home" ? home
                               : root.location === "network" ? network
                               : root.isPlaylists ? playlists : browse
            }
        }
    }

    Component {
        id: browse
        BrowsePage {
            items: root.items
            library: root.library
            app: root.app
            menu: itemMenu
            viewMode: root.effectiveView
            showWhen: root.location === "recent"
            currentUrl: root.app.player.currentUrl
            emptyText: root.searching ? qsTr("Nothing matches “%1”").arg(root.filter)
                     : root.location === "recent" ? qsTr("Nothing played yet")
                     : root.library.empty ? qsTr("Add a folder to start your library") : qsTr("Nothing here yet")
            onOpenFolder: (path) => root.go(path)
        }
    }
    Component { id: home; HomePage { library: root.library; app: root.app; menu: itemMenu } }
    Component { id: musicPlaylistsPage; MusicPlaylistsPage { library: root.library; app: root.app; onOpen: (loc) => root.go(loc) } }
    Component { id: spotifyPage; SpotifyPlaylistPage { library: root.library; app: root.app; playlistId: root.location.slice(14) } }
    Component { id: network; NetworkPage { library: root.library; app: root.app } }
    Component { id: playlists; PlaylistsPage { library: root.library; app: root.app; menu: itemMenu; location: root.location; viewMode: root.viewMode } }
}
