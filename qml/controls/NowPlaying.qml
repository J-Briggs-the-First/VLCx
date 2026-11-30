import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Audio has no picture, so the stage shows what is playing (brief §6). With a visualisation the scene
// fills the screen and the song steps aside: a compact card at the lower left, just above the play bar,
// with the cover and, spaced to its right, the title, artist, album and the rest. With none, the cover
// stays in the middle.
//
// This item covers the whole stage below the top bar, down to the window's bottom edge, so the flames
// burn behind the control bar and keep burning when it hides; `barHeight` keeps the card clear of it.
Item {
    id: root

    required property VlcPlayer player
    signal backRequested()
    // The scene (Settings → Interface → Visualisation): "aurora" | "flames" | "none" | "ext:<name>".
    property string scene: "aurora"
    property real level: 0               // the music's loudness now (Main: from the waveform)
    property real barHeight: 44          // the control bar's height, kept clear at the bottom
    property Visualisations visualisations: null
    signal sceneChosen(string scene)
    readonly property var meta: player.metadata
    property string fallbackArt: ""      // e.g. Spotify's album picture for a file without its own
    readonly property string art: meta.artworkUrl ? meta.artworkUrl.toString() : fallbackArt

    readonly property var extEntry: scene.startsWith("ext:") && visualisations && visualisations.revision >= 0
                                    ? visualisations.find(scene) : ({})
    readonly property bool hasScene: scene === "aurora" || scene === "flames" || !!extEntry.source
    readonly property bool animate: visible && player.playing
    readonly property bool extLoaded: extScene.status === Loader.Ready   // for checks
    readonly property real usable: height - barHeight   // above the bar

    // ---- Scenes -------------------------------------------------------------------------------------
    // Northern lights hanging below the top bar, moving with the music.
    Aurora {
        id: aurora
        objectName: "aurora"
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: root.usable * 0.92
        visible: root.scene === "aurora"
        running: root.animate && visible
        level: root.level
    }
    // Blue flames from the bottom edge, smoke rising to the top.
    BlueFlames {
        id: flames
        objectName: "flames"
        anchors.fill: parent
        visible: root.scene === "flames"
        running: root.animate && visible
        level: root.level
    }
    // One from the visualisations folder (docs/visualisations.md).
    Loader {
        id: extScene
        objectName: "extScene"
        anchors.fill: parent
        active: !!root.extEntry.source
        source: active ? root.extEntry.source + "?v=" + root.visualisations.revision : ""
        onStatusChanged: if (status === Loader.Error) console.info("VLCx: the visualisation " + root.scene + " could not be loaded")
        // What it gets, if it declares these (docs/visualisations.md).
        onLoaded: {
            const v = item
            if ("level" in v) v.level = Qt.binding(() => root.level)
            if ("playing" in v) v.playing = Qt.binding(() => root.animate)
            if ("title" in v) v.title = Qt.binding(() => root.meta.title || root.player.title)
            if ("artist" in v) v.artist = Qt.binding(() => root.meta.artist || "")
            if ("album" in v) v.album = Qt.binding(() => root.meta.album || "")
            if ("art" in v) v.art = Qt.binding(() => root.art)
        }
    }

    // ---- The song -----------------------------------------------------------------------------------
    // Lower left, above the bar: a small card on a soft dark plate so it reads over any scene.
    Rectangle {
        id: plate
        objectName: "nowPlayingCard"
        visible: root.hasScene
        opacity: visible ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
        anchors { left: parent.left; bottom: parent.bottom; leftMargin: 28; bottomMargin: root.barHeight + 22 }
        width: Math.min(cardRow.implicitWidth + 24, root.width - 56)
        height: cardRow.implicitHeight + 24
        radius: Theme.radiusLg
        color: Qt.rgba(0, 0, 0, 0.42)
        border.color: Qt.rgba(1, 1, 1, 0.06)

        RowLayout {
            id: cardRow
            anchors { left: parent.left; verticalCenter: parent.verticalCenter; leftMargin: 12 }
            width: Math.min(implicitWidth, root.width - 80)
            spacing: 16

            CoverArt {
                objectName: "cardCover"
                // Small, so the scene has the screen: about a quarter of the centred cover.
                side: Math.max(72, Math.min(root.usable * 0.15, root.width * 0.1, 112))
                art: root.art
            }
            SongInfo {
                Layout.preferredWidth: Math.min(implicitWidth, 420)
                Layout.maximumWidth: 420
                Layout.alignment: Qt.AlignVCenter
                big: false
                meta: root.meta
                fallbackTitle: root.player.title
            }
        }
    }

    // No visualisation: just the cover, in the middle.
    RowLayout {
        id: centred
        visible: !root.hasScene
        anchors { horizontalCenter: parent.horizontalCenter; verticalCenter: parent.top; verticalCenterOffset: root.usable / 2 }
        width: Math.min(parent.width - 96, 900)
        spacing: 40
        CoverArt {
            side: Math.min(root.usable * 0.55, root.width * 0.38, 420)
            art: root.art
        }
        SongInfo {
            Layout.fillWidth: true
            big: true
            meta: root.meta
            fallbackTitle: root.player.title
        }
    }

    component CoverArt: Rectangle {
        id: cover
        property real side: 160
        property string art: ""
        Layout.preferredWidth: side
        Layout.preferredHeight: side
        radius: side > 200 ? Theme.radiusLg : Theme.radiusMd
        color: Theme.surface
        clip: true
        Image {
            anchors.fill: parent
            visible: cover.art.length > 0
            source: cover.art
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            sourceSize.width: 840
        }
        Icon {
            anchors.centerIn: parent
            visible: cover.art.length === 0
            name: "music"
            size: cover.side * 0.36
            color: Theme.track
            accentColor: Theme.track
        }
    }

    component SongInfo: ColumnLayout {
        id: info
        property bool big: true
        property var meta: ({})
        property string fallbackTitle: ""
        spacing: big ? 8 : 5
        Label {
            Layout.fillWidth: true
            text: info.meta.title || info.fallbackTitle
            wrapMode: Text.WordWrap
            maximumLineCount: info.big ? 3 : 2
            elide: Text.ElideRight
            color: Theme.textStrong
            font.pixelSize: info.big ? 30 : 19
            font.weight: Font.Medium
        }
        Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: [info.meta.artist, info.meta.album].filter(s => s).join(info.big ? "  —  " : "  ·  ")
            elide: Text.ElideRight
            color: Theme.text
            font.pixelSize: info.big ? Theme.fontHeader + 2 : Theme.fontBody + 1
        }
        Label {
            Layout.fillWidth: true
            visible: !!info.meta.nowPlaying
            text: "♪  " + (info.meta.nowPlaying || "")
            elide: Text.ElideRight
            color: Theme.accent
            font.pixelSize: info.big ? Theme.fontHeader : Theme.fontBody
        }
        Label {
            visible: text.length > 0
            text: [info.meta.genre, info.meta.year].filter(s => s).join("  ·  ")
            color: Theme.textMuted
            font.pixelSize: Theme.fontBody
        }
    }

    // ---- Choosing ------------------------------------------------------------------------------------
    VButton {
        id: sceneButton
        objectName: "sceneButton"
        anchors { right: parent.right; top: parent.top; margins: 16 }
        text: "✦  " + (root.scene === "none" ? qsTr("No visualisation")
                       : (root.visualisations && root.visualisations.revision >= 0 ? root.visualisations.find(root.scene).name : "") || qsTr("Aurora")) + "   ▾"
        ToolTip.visible: hovered && !sceneMenu.opened
        ToolTip.text: qsTr("Choose the visualisation")
        onClicked: sceneMenu.opened ? sceneMenu.close() : sceneMenu.popup(sceneButton, sceneButton.width - sceneMenu.width, sceneButton.height + 6)
    }
    VMenu {
        id: sceneMenu
        objectName: "sceneMenu"
        menuWidth: 260
        // Aurora, Flames, then any from the visualisations folder.
        Instantiator {
            model: root.visualisations ? root.visualisations.list : []
            delegate: VMenuItem {
                required property var modelData
                objectName: "scene_" + modelData.id
                text: modelData.name
                selected: root.scene === modelData.id
                onTriggered: root.sceneChosen(modelData.id)
            }
            onObjectAdded: (index, object) => sceneMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => sceneMenu.removeItem(object)
        }
        VMenuItem { objectName: "sceneNone"; text: qsTr("None, just the cover"); selected: root.scene === "none"; onTriggered: root.sceneChosen("none") }
        VMenuSeparator {}
        VMenuItem {
            objectName: "sceneReload"
            text: qsTr("Reload visualisations")
            iconName: "sync"
            onTriggered: {
                extScene.active = false   // let go of the old copy before the cache is cleared
                root.visualisations.reload()
                extScene.active = Qt.binding(() => !!root.extEntry.source)
            }
        }
        VMenuItem {
            objectName: "sceneFolder"
            text: qsTr("Open visualisations folder")
            iconName: "open"
            enabled: Qt.platform.os !== "android"   // there it's inside VLCx's private storage
            onTriggered: root.visualisations.openFolder()
        }
    }

    // The way back (Esc does the same).
    VButton {
        objectName: "backToLibrary"
        anchors { left: parent.left; top: parent.top; margins: 16 }
        text: qsTr("‹  Back to library") + "   Esc"
        onClicked: root.backRequested()
    }
}
