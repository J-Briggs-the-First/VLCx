import QtQuick
import QtQuick.Controls
import VLCx

// Thick seek bar (brief §2: "put the seek bar down here and make it a lot thicker").
// Click or drag to seek. Hovering shows a picture of that moment (brief §2: "thumbnails while
// seeking"), its time and chapter. Chapters split the bar with small gaps, bookmarks are accent ticks
// (brief §8), and with a waveform the bar grows a little and shows how loud each part is (brief §5).
Item {
    id: root

    property real position: 0          // 0..1 from the player
    property real length: 0            // ms
    property bool enabledSeek: true
    property var timeFormatter: (ms) => ""  // supplied by the owner (VlcPlayer.formatTime)
    property SeekPreview preview: null      // pictures; null = time only
    property var chapters: []               // [{ time, name }]
    property var bookmarks: []              // [{ time, name }]
    property var peaks: []                  // 0..1 per column; empty = plain bar
    signal seekRequested(real position)

    readonly property bool dragging: mouse.pressed
    readonly property bool hovering: mouse.containsMouse
    readonly property real shownPosition: dragging ? _dragPosition : position
    readonly property bool hasWave: peaks.length > 0
    // Width of one waveform column (bar + gap) in px; the owner asks for width / waveStep peaks.
    readonly property int waveStep: 3
    property real _dragPosition: 0

    implicitHeight: hasWave ? 22 : Theme.seekHeight
    implicitWidth: 200
    Accessible.role: Accessible.Slider
    Accessible.name: qsTr("Seek")

    function xFor(ms) { return length > 0 ? Math.max(0, Math.min(1, ms / length)) * width : 0 }
    function chapterAt(ms) {
        let name = ""
        for (const c of chapters) if (c.time <= ms) name = c.name
        return name
    }
    // A bookmark within a few pixels of the pointer, so hovering a tick names it.
    function bookmarkNear(x) {
        for (const b of bookmarks) if (Math.abs(xFor(b.time) - x) <= 4) return b.name
        return ""
    }

    Rectangle {
        id: well
        anchors.fill: parent
        radius: Theme.radiusSm
        color: Theme.video

        // Plain bar: the progress fill.
        Rectangle {
            id: progress
            visible: !root.hasWave
            width: Math.max(0, Math.min(1, root.shownPosition)) * parent.width
            height: parent.height
            radius: Theme.radiusSm
            // The played part: a deep shade of the accent ("Player-1.png"); a little brighter on hover.
            color: mouse.containsMouse || root.dragging ? Qt.lighter(Theme.accentSoft, 1.35) : Theme.accentSoft
        }

        // Waveform: the whole wave in the track colour, and the played part over it, clipped.
        Canvas {
            id: waveAll
            visible: root.hasWave
            anchors.fill: parent
            property color colour: Theme.track
            onColourChanged: requestPaint()
            onPaint: root.paintWave(getContext("2d"), width, height, colour)
        }
        Item {
            visible: root.hasWave
            clip: true
            width: Math.max(0, Math.min(1, root.shownPosition)) * parent.width
            height: parent.height
            Canvas {
                id: wavePlayed
                width: well.width
                height: well.height
                property color colour: mouse.containsMouse || root.dragging ? Qt.lighter(Theme.accent, 1.15) : Theme.accent
                onColourChanged: requestPaint()
                onPaint: root.paintWave(getContext("2d"), width, height, colour)
            }
        }

        // Chapter boundaries: small gaps, like a ruler.
        Repeater {
            model: root.length > 0 ? root.chapters.filter(c => c.time > 0) : []
            delegate: Rectangle {
                required property var modelData
                x: root.xFor(modelData.time) - 1
                width: 2
                height: well.height
                color: Theme.surface
            }
        }

        Rectangle {
            id: handle
            visible: root.enabledSeek
            width: 4
            height: parent.height + 2
            anchors.verticalCenter: parent.verticalCenter
            x: Math.max(0, Math.min(parent.width - width, Math.max(0, Math.min(1, root.shownPosition)) * parent.width - width / 2))
            radius: 1
            color: Theme.accent   // the current position: VLC orange (or the chosen accent)
        }
    }

    // Bookmarks: accent ticks standing just above the bar.
    Repeater {
        model: root.length > 0 ? root.bookmarks : []
        delegate: Rectangle {
            required property var modelData
            x: root.xFor(modelData.time) - 1
            y: -3
            width: 2
            height: root.height + 3
            radius: 1
            color: Theme.accent
        }
    }

    function paintWave(ctx, w, h, colour) {
        ctx.reset()
        ctx.fillStyle = colour
        const n = peaks.length
        if (n === 0) return
        const step = w / n
        const bar = Math.max(1, step - 1)
        for (let i = 0; i < n; ++i) {
            const v = Math.max(0.08, peaks[i])     // a hairline even in silence, so the bar stays readable
            const bh = Math.max(1, v * (h - 2))
            ctx.fillRect(i * step, (h - bh) / 2, bar, bh)
        }
    }
    onPeaksChanged: { waveAll.requestPaint(); wavePlayed.requestPaint() }
    onWidthChanged: { waveAll.requestPaint(); wavePlayed.requestPaint() }

    MouseArea {
        id: mouse
        anchors.fill: parent
        anchors.topMargin: -4      // a slightly taller hit area than the drawn bar
        anchors.bottomMargin: -4
        hoverEnabled: true
        enabled: root.enabledSeek
        cursorShape: Qt.PointingHandCursor
        preventStealing: true

        function fraction(x) { return Math.max(0, Math.min(1, x / width)) }

        onPressed: (e) => root._dragPosition = fraction(e.x)
        onPositionChanged: (e) => { if (pressed) root._dragPosition = fraction(e.x) }
        onReleased: (e) => root.seekRequested(fraction(e.x))
    }

    // Hover card: picture (when there is one), time, chapter or bookmark name.
    Rectangle {
        id: card
        objectName: "seekPreviewCard"
        readonly property real pointerX: root.dragging ? root._dragPosition * root.width : mouse.mouseX
        readonly property real ms: mouse.fraction(pointerX) * root.length
        readonly property string frame: root.preview && root.preview.available && visible
                                        ? (root.preview.revision >= 0 ? root.preview.frameAt(ms) : "") : ""
        readonly property string caption: root.bookmarkNear(pointerX) || root.chapterAt(ms)
        visible: (mouse.containsMouse || root.dragging) && root.length > 0
        width: Math.max(timeLabel.implicitWidth, picture.visible ? picture.width : 0, captionLabel.visible ? Math.min(captionLabel.implicitWidth, 220) : 0) + 12
        height: column.implicitHeight + 10
        x: Math.max(0, Math.min(root.width - width, pointerX - width / 2))
        y: -height - 8
        z: 10
        radius: Theme.radiusSm
        color: Theme.surface
        border.color: Theme.border

        Column {
            id: column
            anchors.centerIn: parent
            spacing: 4
            Image {
                id: picture
                anchors.horizontalCenter: parent.horizontalCenter
                visible: card.frame !== "" && status === Image.Ready
                source: card.frame
                width: 192
                height: implicitWidth > 0 ? Math.round(192 * implicitHeight / implicitWidth) : 108
                asynchronous: true
                cache: true
                fillMode: Image.PreserveAspectFit
            }
            Label {
                id: timeLabel
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.timeFormatter(card.ms)
                color: Theme.textStrong
                font.pixelSize: Theme.fontCaption
                font.weight: Font.Medium
            }
            Label {
                id: captionLabel
                anchors.horizontalCenter: parent.horizontalCenter
                visible: card.caption !== ""
                text: card.caption
                width: Math.min(implicitWidth, 220)
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignHCenter
                color: Theme.accent
                font.pixelSize: Theme.fontCaption
            }
        }
    }
}
