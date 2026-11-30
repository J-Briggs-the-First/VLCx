import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Top row, and the window's title bar ("Player.png"): cone, menu, library, folder (the compact library
// beside the video, brief §6), "folder › title", then minimise, maximise, fullscreen and close. Drag it to move the
// window, double-click to maximise. It auto-hides with the bottom bar and stays reachable in
// fullscreen (brief §2). With Settings → Interface → "Use VLCx's title bar" off, the desktop draws the
// frame and the window buttons here are hidden.
Rectangle {
    id: root

    required property VlcPlayer player
    property bool fullscreen: false
    readonly property bool hovered: hover.hovered
    signal toggleFullscreen()
    signal menuClicked()
    signal libraryClicked()
    signal titleClicked()
    property bool libraryOpen: false
    property bool folderActive: false
    property bool windowControls: false     // VLCx draws the window frame
    property bool maximized: false
    signal minimizeClicked()
    signal maximizeClicked()
    signal closeClicked()
    signal wheelTurned(bool up)

    implicitHeight: Theme.barHeight - 4
    color: Theme.surface

    HoverHandler { id: hover }
    // Title-bar behaviour everywhere except the buttons (the title included): drag moves the window (the
    // window manager does the move, so snapping and workspaces work); double-click maximises, or restores
    // when it's already maximised.
    MouseArea {
        id: titleArea
        objectName: "titleArea"
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        property point pressAt
        onPressed: (m) => pressAt = Qt.point(m.x, m.y)
        onPositionChanged: (m) => {
            if (!root.windowControls || root.fullscreen || !(m.buttons & Qt.LeftButton)) return
            if (Math.abs(m.x - pressAt.x) + Math.abs(m.y - pressAt.y) > 4) root.Window.window.startSystemMove()
        }
        onDoubleClicked: (m) => { if (m.button === Qt.LeftButton && !root.fullscreen) root.maximizeClicked() }
        onWheel: (w) => root.wheelTurned(w.angleDelta.y > 0)
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: root.windowControls && !root.fullscreen ? 0 : 8
        spacing: 6

        // App mark: Juxtopposed's cone, in the accent colour as in her frames (guardrails/03 "App mark").
        Icon {
            objectName: "appMark"
            name: "cone"
            size: 20
            color: Theme.accent
            Layout.preferredWidth: 20
            Layout.preferredHeight: 20
            Layout.alignment: Qt.AlignVCenter
            Layout.leftMargin: 2
            Accessible.name: "VLCx"
        }

        IconButton {
            iconName: "more"
            tip: qsTr("Menu")
            onClicked: root.menuClicked()
        }
        IconButton {
            iconName: "library"
            tip: (root.libraryOpen ? qsTr("Back to the player") : qsTr("Library")) + "  ·  " + Hotkeys.labels.library
            active: root.libraryOpen
            onClicked: root.libraryClicked()
        }
        // The folder of what's playing, beside the video (brief §6: the compact library).
        IconButton {
            objectName: "folderButton"
            iconName: "open"
            tip: root.folderActive ? qsTr("Hide this folder") : qsTr("Show this folder")
            active: root.folderActive
            enabled: root.player.hasMedia
            onClicked: root.titleClicked()
        }

        Item { Layout.fillWidth: true }

        // "folder › title": just text, so a double-click here maximises like any title bar.
        Label {
            Layout.maximumWidth: root.width * 0.6
            elide: Text.ElideMiddle
            textFormat: Text.PlainText
            color: root.folderActive ? Theme.accent : Theme.text
            font.pixelSize: Theme.fontBody
            text: !root.player.hasMedia ? "VLCx"
                : (root.player.folderName ? root.player.folderName + "  ›  " : "") + root.player.title
        }

        Item { Layout.fillWidth: true }

        WindowButton {
            visible: root.windowControls && !root.fullscreen
            objectName: "minimizeButton"
            iconName: "winMinimize"
            tip: qsTr("Minimise")
            onClicked: root.minimizeClicked()
        }
        WindowButton {
            visible: root.windowControls && !root.fullscreen
            objectName: "maximizeButton"
            iconName: root.maximized ? "winRestore" : "winMaximize"
            tip: root.maximized ? qsTr("Restore") : qsTr("Maximise")
            onClicked: root.maximizeClicked()
        }
        WindowButton {
            objectName: "fullscreenButton"
            iconName: root.fullscreen ? "fullscreenExit" : "fullscreen"
            tip: (root.fullscreen ? qsTr("Exit fullscreen") + "  ·  Esc" : qsTr("Fullscreen") + "  ·  " + Hotkeys.labels.fullscreen)
            onClicked: root.toggleFullscreen()
        }
        WindowButton {
            visible: root.windowControls && !root.fullscreen
            objectName: "closeButton"
            iconName: "close"
            danger: true
            tip: qsTr("Close") + "  ·  " + Hotkeys.labels.quit
            onClicked: root.closeClicked()
        }
    }

    // Flat, full-height buttons like a title bar's; close turns red on hover.
    component WindowButton: AbstractButton {
        id: wb
        property string iconName
        property string tip
        property bool danger: false
        Layout.preferredWidth: 38
        Layout.fillHeight: true
        Layout.topMargin: -1
        focusPolicy: Qt.NoFocus
        hoverEnabled: true
        Accessible.name: tip
        ToolTip.visible: hovered && !danger
        ToolTip.delay: 600
        ToolTip.text: tip
        background: Rectangle {
            color: wb.danger && (wb.hovered || wb.pressed) ? (wb.pressed ? "#A3241A" : "#C42B1C")
                 : wb.pressed ? Theme.track : wb.hovered ? Theme.raised : "transparent"
        }
        contentItem: Item {
            Icon {
                anchors.centerIn: parent
                name: wb.iconName
                size: 16
                color: wb.danger && wb.hovered ? "#FFFFFF" : (wb.hovered ? Theme.textStrong : Theme.text)
            }
        }
    }
}
