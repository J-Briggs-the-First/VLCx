import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Subtitle timeline (brief §5: "shows when lines appear, so syncing is drag-to-align").
// A window around the playhead: the sound's waveform underneath, each subtitle line as a block where it
// will appear (its time plus the current delay). Drag the strip sideways to move every line, or press
// "This line starts now" while you hear it. Lines come from a subtitle file (libVLC 3 can't hand out
// embedded ones); VLC still renders them.
ColumnLayout {
    id: root

    required property VlcPlayer player
    required property var app
    property Waveform waveform: null
    property int windowMs: 10000      // 10 s: a two-second line is about a fifth of the strip
    property int fileIndex: 0

    readonly property var files: player.subtitleFiles
    readonly property url file: files.length > 0 ? files[Math.min(fileIndex, files.length - 1)].url : ""
    readonly property real now: player.time
    readonly property real from: now - windowMs / 2
    readonly property real to: now + windowMs / 2
    readonly property real delay: player.subtitleDelay
    readonly property real scale: strip.width > 0 ? strip.width / windowMs : 0
    // Lines in view, positioned where they show (original time + delay).
    readonly property var lines: cues.count > 0 ? cues.between(from - delay, to - delay) : []
    readonly property int showing: cues.count > 0 ? cues.indexAt(now - delay) : -1

    Layout.fillWidth: true
    spacing: 8

    onFilesChanged: fileIndex = 0
    SubtitleCues { id: cues; source: root.file }

    // The line whose (shifted) start is nearest the playhead: what "starts now" moves.
    function nearestLine() {
        let best = null
        for (const l of cues.between(now - delay - 4000, now - delay + 4000))
            if (!best || Math.abs(l.start + delay - now) < Math.abs(best.start + delay - now)) best = l
        return best
    }
    function lineStartsNow() {
        const l = nearestLine()
        if (!l) return
        player.subtitleDelay = Math.round(now - l.start)
        app.act(qsTr("Subtitles %1 s").arg((player.subtitleDelay / 1000).toFixed(3)), "")
    }

    // ---- No file: explain, offer to add one
    Label {
        visible: root.files.length === 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.player.hasMedia
              ? qsTr("The timeline reads lines from a subtitle file (.srt, .vtt, .ass). Subtitles inside the video file can't be read ahead with this version of the VLC engine.")
              : qsTr("Play something with a subtitle file to see its lines here.")
        color: Theme.textMuted
        font.pixelSize: Theme.fontCaption
    }
    VButton {
        visible: root.files.length === 0 && root.player.hasMedia
        text: qsTr("Add subtitle file…")
        onClicked: root.app.addSubtitle()
    }

    // ---- File picker (when there are several)
    VComboBox {
        visible: root.files.length > 1
        Layout.fillWidth: true
        model: root.files
        textRole: "name"
        currentIndex: root.fileIndex
        onActivated: (i) => root.fileIndex = i
    }
    Label {
        visible: root.files.length === 1 || cues.error !== ""
        Layout.fillWidth: true
        elide: Text.ElideMiddle
        text: cues.error !== "" ? cues.error : qsTr("From %1").arg(root.files.length ? root.files[0].name : "")
        color: cues.error !== "" ? Theme.accent : Theme.textMuted
        font.pixelSize: Theme.fontCaption
    }

    // ---- The strip
    Rectangle {
        id: strip
        objectName: "subtitleTimelineStrip"
        visible: root.files.length > 0 && cues.count > 0
        Layout.fillWidth: true
        implicitHeight: 104
        radius: Theme.radiusSm
        color: Theme.video
        clip: true

        // Waveform: speech shows as bumps, so lines can be lined up with it.
        Canvas {
            id: wave
            anchors.fill: parent
            readonly property var values: root.waveform && root.waveform.ready && width > 0
                                          ? (root.waveform.revision >= 0 ? root.waveform.range(root.from, root.to, Math.floor(width / 3)) : []) : []
            onValuesChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                ctx.fillStyle = Theme.track
                const n = values.length
                for (let i = 0; i < n; ++i) {
                    const h = Math.max(1, values[i] * (height - 30))
                    ctx.fillRect(i * width / n, height - 6 - h, Math.max(1, width / n - 1), h)
                }
            }
        }

        // Second ticks along the top.
        Repeater {
            model: Math.floor(root.windowMs / 1000) + 2
            delegate: Rectangle {
                required property int index
                readonly property real t: Math.ceil(root.from / 1000) * 1000 + index * 1000
                x: (t - root.from) * root.scale
                width: 1
                height: t % 5000 === 0 ? 8 : 4
                color: Theme.border
            }
        }

        // Subtitle lines
        Repeater {
            model: root.lines
            delegate: Rectangle {
                required property var modelData
                readonly property bool live: modelData.index === root.showing
                x: (modelData.start + root.delay - root.from) * root.scale
                width: Math.max(3, (modelData.end - modelData.start) * root.scale)
                y: 16
                height: 34
                radius: 3
                color: live ? Theme.accent : Theme.accentSoft
                border.color: Theme.accent
                border.width: 1
                Label {
                    anchors.fill: parent
                    anchors.margins: 4
                    text: modelData.text.replace(/\n/g, " ")
                    elide: Text.ElideRight
                    verticalAlignment: Text.AlignVCenter
                    color: parent.live ? Theme.base : Theme.textStrong
                    font.pixelSize: Theme.fontCaption
                }
            }
        }

        // Playhead
        Rectangle { x: parent.width / 2 - 1; width: 2; height: parent.height; color: Theme.textStrong }

        // Drag sideways: every line moves with the pointer (right = later).
        MouseArea {
            id: drag
            anchors.fill: parent
            cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
            property real startX: 0
            property real startDelay: 0
            onPressed: (e) => { startX = e.x; startDelay = root.player.subtitleDelay }
            onPositionChanged: (e) => {
                if (!pressed || root.scale <= 0) return
                const ms = Math.round((startDelay + (e.x - startX) / root.scale) / 10) * 10
                root.player.subtitleDelay = Math.max(-60000, Math.min(60000, ms))
            }
            onWheel: (w) => {   // wheel zooms the window
                const steps = [10000, 20000, 60000]
                const i = steps.indexOf(root.windowMs)
                root.windowMs = steps[Math.max(0, Math.min(2, i + (w.angleDelta.y > 0 ? -1 : 1)))]
            }
        }

        Label {
            anchors { left: parent.left; bottom: parent.bottom; margins: 4 }
            text: qsTr("Drag to shift every line")
            color: Theme.textMuted
            font.pixelSize: Theme.fontCaption - 1
        }
    }

    // ---- Under the strip: delay, quick sync, zoom
    RowLayout {
        visible: strip.visible
        Layout.fillWidth: true
        spacing: 6
        Label {
            text: (root.delay > 0 ? "+" : "") + (root.delay / 1000).toFixed(2) + " s"
            color: root.delay !== 0 ? Theme.accent : Theme.textMuted
            font.pixelSize: Theme.fontBody
            Layout.preferredWidth: 62
        }
        VButton {
            objectName: "lineStartsNowButton"
            implicitHeight: 28
            leftPadding: 10; rightPadding: 10
            text: qsTr("This line starts now")
            ToolTip.visible: hovered
            ToolTip.text: qsTr("When you hear a line begin, press this: the nearest line moves to the playhead.")
            onClicked: root.lineStartsNow()
        }
        Item { Layout.fillWidth: true }
        ChipGroup {
            width: 120
            columns: 3
            model: [{ value: 10000, label: "10 s" }, { value: 20000, label: "20 s" }, { value: 60000, label: "1 min" }]
            current: root.windowMs
            onPicked: (v) => root.windowMs = v
        }
    }
}
