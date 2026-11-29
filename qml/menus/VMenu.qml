import QtQuick
import QtQuick.Controls
import VLCx

// Menu styled after "right-click menu.png": dark panel, two-tone icons, shortcuts on the right.
// Sub-menus get their row from `delegate`, which reads the sub-menu's own iconName.
Menu {
    id: root

    property string iconName: ""
    property int menuWidth: 260

    padding: 6
    overlap: 4
    cascade: true

    delegate: VMenuItem {}

    background: Rectangle {
        implicitWidth: root.menuWidth
        color: Theme.surface
        radius: Theme.radiusMd
        border.color: Theme.border
    }

    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fadeIn } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.fadeIn } }
}
