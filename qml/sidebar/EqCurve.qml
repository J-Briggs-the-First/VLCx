import QtQuick
import QtQuick.Shapes
import VLCx

// A tiny picture of an equalizer setting: the "friendly presets with preview icons" from brief §5.
Shape {
    id: root

    property var bands: []          // dB values, -20..20
    property color color: Theme.accent

    implicitWidth: 64
    implicitHeight: 28
    antialiasing: true

    function yFor(db) { return height / 2 - (Math.max(-20, Math.min(20, db)) / 20) * (height / 2 - 2) }

    ShapePath {
        strokeColor: Theme.track
        strokeWidth: 1
        fillColor: "transparent"
        startX: 0; startY: root.height / 2
        PathLine { x: root.width; y: root.height / 2 }
    }
    ShapePath {
        strokeColor: root.color
        strokeWidth: 1.5
        fillColor: "transparent"
        capStyle: ShapePath.RoundCap
        joinStyle: ShapePath.RoundJoin
        startX: 0
        startY: root.yFor(root.bands.length > 0 ? root.bands[0] : 0)
        PathPolyline {
            path: {
                const pts = []
                const n = root.bands.length
                for (let i = 0; i < n; ++i)
                    pts.push(Qt.point(n > 1 ? i * root.width / (n - 1) : 0, root.yFor(root.bands[i])))
                return pts
            }
        }
    }
}
