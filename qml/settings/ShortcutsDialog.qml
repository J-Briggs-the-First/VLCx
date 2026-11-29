import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Keyboard shortcuts (brief §9: hotkeys in their own dialog, with a direct menu entry; F1).
// Laid out like the Settings window: groups on the left (plus All and Changed), the actions on the
// right with their keys drawn as keycaps. Search by name, or "Find by key": press a key to see what it
// does. Click a row (or Enter on it) to change its key: press the new keys (Esc cancels, Backspace
// removes it). A key already in use is reported and can be taken over; changed keys show VLC's
// default and can be reset one by one or all at once.
VDialog {
    id: root

    property string filter: ""
    property string group: ""            // "" = all, "*changed" = only changed ones, else a group name
    property bool findingKey: false      // "Find by key": the next key press filters by that key
    property string keyFilter: ""
    property string capturing: ""        // action id waiting for a key press
    property string pendingKey: ""       // captured key that is already used
    property string conflictWith: ""
    property int revision: 0
    readonly property var all: revision >= 0 ? Hotkeys.actions() : []   // revision: re-read after changes
    readonly property int changedCount: all.filter(a => !a.isDefault).length
    readonly property var groups: {
        const out = []
        for (const a of all) {
            let g = out.find(x => x.name === a.group)
            if (!g) { g = { name: a.group, count: 0 }; out.push(g) }
            g.count++
        }
        return out
    }
    readonly property var shown: all.filter(a =>
        (group === "" || (group === "*changed" ? !a.isDefault : a.group === group))
        && (keyFilter === "" || a.key === keyFilter)
        && (filter === "" || (a.label + " " + a.group + " " + a.display).toLowerCase().includes(filter.toLowerCase())))

    function labelOf(id) { return (all.find(a => a.id === id) || {}).label || id }
    function begin(id) {
        findingKey = false; capturing = id; pendingKey = ""; conflictWith = ""
        const i = shown.findIndex(a => a.id === id)
        if (i >= 0) list.positionViewAtIndex(i, ListView.Center)   // keep the row being changed in view
        catcher.forceActiveFocus()
    }
    function finish() { capturing = ""; pendingKey = ""; conflictWith = ""; revision++ }
    function startFindKey() { finish(); keyFilter = ""; findingKey = true; catcher.forceActiveFocus() }
    function clearFilters() { filter = ""; searchField.text = ""; keyFilter = ""; findingKey = false }
    // "Ctrl+Alt+←" → ["Ctrl", "Alt", "←"]; the + key itself stays a key.
    function keycaps(display) {
        if (!display) return []
        if (display === "+") return ["+"]
        if (display.endsWith("++")) return display.slice(0, -2).split("+").concat(["+"])
        return display.split("+")
    }

    title: qsTr("Keyboard shortcuts")
    dialogWidth: 900
    height: Math.min(680, (parent ? parent.height : 680) - 40)
    onAboutToShow: { group = ""; clearFilters(); finish() }
    Connections { target: Hotkeys; function onChanged() { root.revision++ } }

    // Catches the next key press while changing a shortcut or finding by key (before any window
    // shortcut sees it).
    Item {
        id: catcher
        width: 0; height: 0
        focus: root.capturing.length > 0 || root.findingKey
        Keys.onShortcutOverride: (e) => e.accepted = root.capturing.length > 0 || root.findingKey
        Keys.onPressed: (e) => {
            if (root.capturing.length === 0 && !root.findingKey) return
            e.accepted = true
            if (e.key === Qt.Key_Escape) { root.findingKey = false; root.finish(); return }
            const seq = Hotkeys.sequenceFor(e.key, e.modifiers)
            if (root.findingKey) {
                if (seq.length === 0) return
                root.keyFilter = seq
                root.findingKey = false
                root.group = ""
                return
            }
            if (e.key === Qt.Key_Backspace || e.key === Qt.Key_Delete) { Hotkeys.assign(root.capturing, ""); root.finish(); return }
            if (seq.length === 0) return                       // a modifier on its own: keep waiting
            const clash = Hotkeys.trySet(root.capturing, seq)
            if (clash.length === 0) { root.finish(); return }
            root.pendingKey = seq
            root.conflictWith = clash
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 16

        // ---- Groups
        ColumnLayout {
            Layout.preferredWidth: 210
            Layout.maximumWidth: 210
            Layout.fillHeight: true
            Layout.alignment: Qt.AlignTop
            spacing: 2
            GroupRow { objectName: "groupAll"; label: qsTr("All shortcuts"); count: root.all.length; key: "" }
            GroupRow { objectName: "groupChanged"; label: qsTr("Changed"); count: root.changedCount; key: "*changed"; accentCount: root.changedCount > 0 }
            Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; Layout.bottomMargin: 6; implicitHeight: 1; color: Theme.border }
            Repeater {
                model: root.groups
                delegate: GroupRow {
                    required property var modelData
                    label: modelData.name
                    count: modelData.count
                    key: modelData.name
                }
            }
            Item { Layout.fillHeight: true }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("The defaults are VLC's own keys, so what you know from VLC works here.")
                color: Theme.textMuted
                font.pixelSize: Theme.fontCaption
            }
        }

        // ---- Actions
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                VTextField {
                    id: searchField
                    objectName: "shortcutSearch"
                    Layout.fillWidth: true
                    leftPadding: 34
                    placeholderText: qsTr("Search actions")
                    onTextChanged: root.filter = text.trim()
                    Icon { anchors.verticalCenter: parent.verticalCenter; x: 10; name: "search"; size: 15; color: Theme.textMuted }
                }
                VButton {
                    objectName: "findByKeyButton"
                    text: root.findingKey ? qsTr("Press a key…") : qsTr("Find by key")
                    primary: root.findingKey
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Press any key to see which action it does")
                    onClicked: root.findingKey ? (root.findingKey = false) : root.startFindKey()
                }
            }

            // Active key filter
            RowLayout {
                visible: root.keyFilter !== ""
                spacing: 8
                Label { text: qsTr("Actions on"); color: Theme.textMuted; font.pixelSize: Theme.fontBody }
                Keycaps { keys: root.keycaps(Hotkeys.display(root.keyFilter)) }
                Label {
                    visible: root.shown.length === 0
                    text: qsTr("— nothing uses this key, it's free")
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontBody
                }
                IconButton { iconName: "close"; tip: qsTr("Show all"); onClicked: root.keyFilter = "" }
            }

            // Conflict bar
            Rectangle {
                Layout.fillWidth: true
                visible: root.conflictWith.length > 0
                implicitHeight: conflictRow.implicitHeight + 16
                radius: Theme.radiusSm
                color: Theme.accentSoft
                border.color: Theme.accent
                RowLayout {
                    id: conflictRow
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 10 }
                    spacing: 8
                    Keycaps { keys: root.keycaps(Hotkeys.display(root.pendingKey)) }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("is already used by “%1”.").arg(root.labelOf(root.conflictWith))
                        color: Theme.textStrong
                        font.pixelSize: Theme.fontBody
                    }
                    VButton { text: qsTr("Use it here instead"); primary: true
                              onClicked: { Hotkeys.assign(root.capturing, root.pendingKey); root.finish() } }
                    VButton { text: qsTr("Cancel"); onClicked: root.finish() }
                }
            }

            ListView {
                id: list
                objectName: "shortcutList"
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: root.shown
                spacing: 2
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                section.property: root.group === "" && root.keyFilter === "" && root.filter === "" ? "group" : ""
                section.delegate: Label {
                    required property string section
                    topPadding: 12
                    bottomPadding: 6
                    leftPadding: 10
                    text: section
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontCaption
                    font.capitalization: Font.AllUppercase
                    font.letterSpacing: 0.6
                }
                delegate: Rectangle {
                    id: row
                    required property var modelData
                    readonly property bool waiting: root.capturing === modelData.id
                    width: ListView.view.width - 12
                    height: 42
                    radius: Theme.radiusSm
                    color: waiting ? Theme.accentSoft : (rowArea.containsMouse || rowFocus.activeFocus ? Theme.raised : "transparent")
                    border.width: waiting ? 1 : 0
                    border.color: Theme.accent

                    MouseArea {
                        id: rowArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.begin(row.modelData.id)
                    }
                    FocusScope {   // keyboard: Tab to a row, Enter to change it
                        id: rowFocus
                        anchors.fill: parent
                        activeFocusOnTab: true
                        Keys.onReturnPressed: root.begin(row.modelData.id)
                        Keys.onEnterPressed: root.begin(row.modelData.id)
                        Accessible.role: Accessible.Button
                        Accessible.name: qsTr("%1: %2. Press Enter to change.").arg(row.modelData.label).arg(row.modelData.display || qsTr("no key"))
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 6
                        spacing: 10
                        Rectangle {   // changed marker
                            width: 6; height: 6; radius: 3
                            color: row.modelData.isDefault ? "transparent" : Theme.accent
                        }
                        Label {
                            Layout.fillWidth: true
                            text: row.modelData.label
                            elide: Text.ElideRight
                            color: Theme.textStrong
                            font.pixelSize: Theme.fontBody
                        }
                        Label {
                            visible: !row.modelData.isDefault && !row.waiting
                            text: qsTr("VLC: %1").arg(row.modelData.defaultKey ? Hotkeys.display(row.modelData.defaultKey) : qsTr("none"))
                            color: Theme.textMuted
                            font.pixelSize: Theme.fontCaption
                        }
                        Label {
                            visible: row.waiting
                            text: qsTr("Press the new keys…")
                            color: Theme.accent
                            font.pixelSize: Theme.fontBody
                        }
                        Keycaps {
                            visible: !row.waiting && row.modelData.display !== ""
                            keys: root.keycaps(row.modelData.display)
                        }
                        Label {
                            visible: !row.waiting && row.modelData.display === ""
                            text: qsTr("Not set")
                            color: Theme.textMuted
                            font.pixelSize: Theme.fontBody
                        }
                        IconButton {
                            iconName: "recent"
                            tip: qsTr("Back to VLC's key")
                            opacity: row.modelData.isDefault ? 0 : 1
                            enabled: !row.modelData.isDefault
                            onClicked: Hotkeys.reset(row.modelData.id)
                        }
                    }
                }
                Label {
                    anchors.centerIn: parent
                    visible: list.count === 0 && root.keyFilter === ""
                    text: root.group === "*changed" ? qsTr("Nothing changed: these are all VLC's keys.") : qsTr("No action matches “%1”.").arg(root.filter)
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontBody
                }
            }

            Label {
                Layout.fillWidth: true
                text: root.capturing.length > 0 ? qsTr("Press the new keys. Esc cancels, Backspace removes the shortcut.")
                     : root.findingKey ? qsTr("Press any key or combination. Esc cancels.")
                     : qsTr("Click an action, or Tab to it and press Enter, to change its key.")
                color: root.capturing.length > 0 || root.findingKey ? Theme.accent : Theme.textMuted
                font.pixelSize: Theme.fontCaption
            }
        }
    }

    buttons: [
        VButton { text: qsTr("Reset all to VLC's keys"); enabled: root.changedCount > 0; onClicked: Hotkeys.resetAll() },
        VButton { text: qsTr("Done"); primary: true; onClicked: root.close() }
    ]

    // A group in the left column: name and count; the current one is highlighted like Settings.
    component GroupRow: AbstractButton {
        id: gr
        property string label
        property int count
        property string key
        property bool accentCount: false
        readonly property bool current: root.group === key
        Layout.fillWidth: true
        implicitHeight: 32
        hoverEnabled: true
        onClicked: { root.group = key; root.keyFilter = "" }
        background: Rectangle {
            radius: Theme.radiusSm
            color: gr.current ? Theme.raised : (gr.hovered ? Qt.darker(Theme.raised, 1.15) : "transparent")
            Rectangle { visible: gr.current; width: 3; height: 16; radius: 1.5; anchors.verticalCenter: parent.verticalCenter; color: Theme.accent }
        }
        contentItem: RowLayout {
            spacing: 6
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 8
                text: gr.label
                elide: Text.ElideRight
                color: gr.current ? Theme.textStrong : Theme.text
                font.pixelSize: Theme.fontBody
            }
            Label {
                text: gr.count
                color: gr.accentCount ? Theme.accent : Theme.textMuted
                font.pixelSize: Theme.fontCaption
            }
        }
    }

    // Keys as keycaps: [Ctrl] [Alt] [←]
    component Keycaps: Row {
        property var keys: []
        spacing: 4
        Repeater {
            model: parent.keys
            delegate: Rectangle {
                required property string modelData
                width: Math.max(26, capLabel.implicitWidth + 14)
                height: 24
                radius: 4
                color: Theme.raised
                border.color: Theme.border
                Rectangle {   // the key's lower edge
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                    height: 2
                    radius: 4
                    color: Theme.track
                }
                Label {
                    id: capLabel
                    anchors.centerIn: parent
                    anchors.verticalCenterOffset: -1
                    text: modelData
                    color: Theme.textStrong
                    font.pixelSize: Theme.fontCaption + 1
                    font.weight: Font.Medium
                }
            }
        }
    }
}
