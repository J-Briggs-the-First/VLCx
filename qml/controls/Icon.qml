import QtQuick
import QtQuick.Shapes
import VLCx

// Draws an icon from Icons.paths (20x20 grid) at any size and colour.
Item {
    id: root

    required property string name
    property color color: Theme.text
    property color accentColor: color   // two-tone icons: fill parts use this (menus, brief §1)
    property real size: Theme.iconSize

    readonly property var _def: Icons.paths[name] || ({})

    implicitWidth: size
    implicitHeight: size

    Shape {
        width: 20
        height: 20
        scale: root.size / 20
        transformOrigin: Item.TopLeft
        antialiasing: true

        ShapePath {
            strokeWidth: -1
            strokeColor: "transparent"
            fillColor: root.accentColor
            PathSvg { path: root._def.fill || "" }
        }
        ShapePath {
            strokeWidth: 1.5
            strokeColor: root._def.stroke ? root.color : "transparent"
            fillColor: "transparent"
            capStyle: ShapePath.SquareCap
            joinStyle: ShapePath.MiterJoin
            PathSvg { path: root._def.stroke || "" }
        }
    }
}
