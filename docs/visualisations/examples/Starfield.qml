import QtQuick

// An example visualisation for VLCx's visualisations folder (docs/visualisations.md): stars flying out of
// the middle of the screen, faster and brighter when the music is louder. Plain QtQuick; nothing to build.
//
// Copy this file (and Starfield.json beside it, for its name) into the visualisations folder, then choose
// "Reload visualisations" in the menu at the top right of the now-playing screen.
Item {
    id: root

    // VLCx sets these when they exist; all are optional.
    property real level: 0          // the music's loudness now, 0…1
    property bool playing: false    // true while the screen shows and the music plays
    property string title: ""
    property string artist: ""
    property string album: ""
    property string art: ""         // the cover's address

    property var stars: []
    property real speed: 0.2

    function reset(s) {
        s.x = (Math.random() - 0.5) * 2
        s.y = (Math.random() - 0.5) * 2
        s.z = 0.2 + Math.random() * 0.8
    }
    Component.onCompleted: {
        const list = []
        for (let i = 0; i < 260; ++i) {
            const s = {}
            reset(s)
            list.push(s)
        }
        stars = list
    }

    Timer {
        interval: 33
        repeat: true
        running: root.playing && root.visible
        onTriggered: {
            root.speed += ((0.15 + root.level * 1.4) - root.speed) * 0.15
            for (const s of root.stars) {
                s.z -= root.speed * 0.033
                if (s.z <= 0.02) {
                    root.reset(s)
                    s.z = 1
                }
            }
            canvas.requestPaint()
        }
    }

    Canvas {
        id: canvas
        anchors.fill: parent
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const cx = width / 2, cy = height / 2, k = Math.min(width, height) * 0.5
            for (const s of root.stars) {
                const x = cx + s.x / s.z * k, y = cy + s.y / s.z * k
                if (x < 0 || y < 0 || x > width || y > height)
                    continue
                const a = Math.min(1, (1 - s.z) * (0.6 + root.level))
                const r = Math.max(0.6, (1 - s.z) * 2.6)
                ctx.fillStyle = Qt.rgba(0.85, 0.9, 1, a)
                ctx.beginPath()
                ctx.arc(x, y, r, 0, Math.PI * 2)
                ctx.fill()
            }
        }
    }
}
