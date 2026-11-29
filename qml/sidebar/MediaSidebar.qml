import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// The media sidebar (brief §5): VLC's "Adjustments and Effects" window, which covered half the video,
// becomes a panel beside it with four tabs. Opened from the bar's settings button or Ctrl+E.
Rectangle {
    id: root

    required property VlcPlayer player
    required property VideoSurface surface
    required property PresetStore presets
    required property var app
    property string tab: "subtitles"     // "playback" | "video" | "audio" | "subtitles"
    // The subtitle timeline is on screen (it wants the waveform).
    readonly property bool timelineShown: visible && tab === "subtitles"
    signal closeRequested()

    color: Theme.surface

    // Left hairline separating it from the video
    Rectangle { anchors { left: parent.left; top: parent.top; bottom: parent.bottom } width: 1; color: Theme.border }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 1
        spacing: 0

        // Tab strip on the dark header, as in "Subtitles.png"
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 44
            color: Theme.video
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 4
                anchors.rightMargin: 4
                spacing: 0
                VTabButton { iconName: "playback"; label: qsTr("Playback"); compact: root.width < 420; current: root.tab === "playback"; onClicked: root.tab = "playback" }
                VTabButton { iconName: "video"; label: qsTr("Video"); compact: root.width < 420; current: root.tab === "video"; onClicked: root.tab = "video" }
                VTabButton { iconName: "audio"; label: qsTr("Audio"); compact: root.width < 420; current: root.tab === "audio"; onClicked: root.tab = "audio" }
                VTabButton { iconName: "subtitles"; label: qsTr("Subtitles"); compact: root.width < 420; current: root.tab === "subtitles"; onClicked: root.tab = "subtitles" }
                IconButton { iconName: "close"; tip: qsTr("Close") + "  ·  Ctrl+E"; onClicked: root.closeRequested() }
            }
        }

        Flickable {
            id: flick
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: pages.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}

            ColumnLayout {
                id: pages
                width: flick.width
                spacing: 0
                PlaybackPage { Layout.fillWidth: true; visible: root.tab === "playback"; player: root.player; app: root.app }
                VideoPage { Layout.fillWidth: true; pageWidth: flick.width; visible: root.tab === "video"; player: root.player; surface: root.surface; app: root.app }
                AudioPage { Layout.fillWidth: true; pageWidth: flick.width; visible: root.tab === "audio"; player: root.player; app: root.app }
                SubtitlesPage { Layout.fillWidth: true; visible: root.tab === "subtitles"; player: root.player; app: root.app }
            }
        }

        PresetBar {
            Layout.fillWidth: true
            app: root.app
            player: root.player
            presets: root.presets
        }
    }

    onTabChanged: flick.contentY = 0
}
