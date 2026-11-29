import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import VLCx

// The queue (brief §2, §6): what plays next, in order. Drag ≡ to reorder, drop files to add,
// remove with ✕, save it as a playlist. Opened from the bar's queue button.
Rectangle {
    id: root

    required property VlcPlayer player
    required property QueueModel queue
    required property Library library
    required property var app
    signal closeRequested()

    property bool naming: false

    color: Theme.surface
    Rectangle { anchors { left: parent.left; top: parent.top; bottom: parent.bottom } width: 1; color: Theme.border }

    // Files dropped anywhere on the panel join the queue.
    DropArea {
        anchors.fill: parent
        keys: ["text/uri-list"]
        onDropped: (drop) => { if (drop.hasUrls) { root.player.enqueue(drop.urls); drop.accept() } }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 1
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 44
            color: Theme.video
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 4
                Icon { name: "queue"; size: 16; color: Theme.accent; accentColor: Theme.accent }
                Label { text: qsTr("Queue"); color: Theme.textStrong; font.pixelSize: Theme.fontBody }
                Label { Layout.fillWidth: true; text: root.queue.count > 0 ? "  ·  " + qsTr("%n item(s)", "", root.queue.count) : ""
                        color: Theme.textMuted; font.pixelSize: Theme.fontCaption }
                IconButton { iconName: "loop"; active: root.player.loopMode !== "off"
                             tip: qsTr("Loop: %1").arg(root.player.loopMode) + "  ·  L"; onClicked: root.app.setLoop(root.player.cycleLoopMode()) }
                IconButton { iconName: "shuffle"; active: root.player.shuffle; tip: qsTr("Shuffle") + "  ·  R"; onClicked: root.app.toggleShuffle() }
                IconButton { iconName: "close"; tip: qsTr("Close"); onClicked: root.closeRequested() }
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: root.queue
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            moveDisplaced: Transition { NumberAnimation { properties: "y"; duration: 120 } }

            Label {
                anchors.centerIn: parent
                width: parent.width - 48
                visible: list.count === 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: qsTr("The queue is empty.\nDrop files here, or use “Add to queue” in the library.")
                color: Theme.textMuted
                font.pixelSize: Theme.fontBody
            }

            delegate: Item {
                id: slot
                required property int index
                required property string title
                required property bool isCurrent
                required property int number
                width: ListView.view.width
                height: 44

                // Reordering: drag the handle; whichever row it passes over trades places.
                DropArea {
                    anchors.fill: parent
                    keys: ["vlcx-queue-row"]
                    onEntered: (drag) => root.queue.move(drag.source.rowIndex, slot.index)
                }

                Rectangle {
                    id: row
                    readonly property int rowIndex: slot.index
                    width: slot.width
                    height: slot.height
                    color: slot.isCurrent ? Theme.accentSoft : (rowHover.hovered ? Theme.raised : "transparent")
                    Drag.active: handle.drag.active
                    Drag.source: row
                    Drag.keys: ["vlcx-queue-row"]
                    Drag.hotSpot.y: height / 2
                    states: State {
                        when: handle.drag.active
                        ParentChange { target: row; parent: list }
                        PropertyChanges { target: row; opacity: 0.9; z: 10 }
                    }
                    HoverHandler { id: rowHover }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 4
                        anchors.rightMargin: 4
                        spacing: 6
                        Item {
                            implicitWidth: 24; implicitHeight: 28
                            Icon { anchors.centerIn: parent; name: "drag"; size: 16; color: Theme.textMuted; accentColor: Theme.textMuted }
                            MouseArea {
                                id: handle
                                anchors.fill: parent
                                cursorShape: drag.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                                drag.target: row
                                drag.axis: Drag.YAxis
                                onReleased: { row.Drag.drop(); row.x = 0; row.y = 0 }
                            }
                        }
                        Label {
                            Layout.preferredWidth: 22
                            horizontalAlignment: Text.AlignRight
                            visible: !slot.isCurrent
                            text: slot.number
                            color: Theme.textMuted
                            font.pixelSize: Theme.fontCaption
                        }
                        Icon {
                            visible: slot.isCurrent
                            Layout.preferredWidth: 22
                            name: root.player.playing ? "play" : "pause"
                            size: 14
                            color: Theme.accent
                        }
                        Label {
                            Layout.fillWidth: true
                            text: slot.title
                            elide: Text.ElideMiddle
                            color: slot.isCurrent ? Theme.accent : Theme.textStrong
                            font.pixelSize: Theme.fontBody
                            MouseArea { anchors.fill: parent; onDoubleClicked: root.queue.play(slot.index); onClicked: root.queue.play(slot.index) }
                        }
                        IconButton {
                            visible: !slot.isCurrent
                            opacity: rowHover.hovered ? 1 : 0
                            iconName: "close"
                            tip: qsTr("Remove from queue")
                            onClicked: root.queue.remove(slot.index)
                        }
                    }
                }
            }
        }

        // Footer: add, save as playlist, clear
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: footer.implicitHeight + 20
            color: Theme.video
            ColumnLayout {
                id: footer
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10 }
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    visible: !root.naming
                    spacing: 6
                    VButton { text: qsTr("Add files…"); onClicked: addDialog.open() }
                    VButton { text: qsTr("Save as playlist…"); enabled: root.queue.count > 0
                              onClicked: { root.naming = true; nameField.text = ""; nameField.forceActiveFocus() } }
                    Item { Layout.fillWidth: true }
                    VButton { text: qsTr("Clear"); enabled: root.queue.count > 1; onClicked: root.player.clearQueue()
                              ToolTip.visible: hovered; ToolTip.text: qsTr("Removes everything except what's playing") }
                }
                RowLayout {
                    Layout.fillWidth: true
                    visible: root.naming
                    spacing: 6
                    VTextField { id: nameField; Layout.fillWidth: true; placeholderText: qsTr("Playlist name"); onAccepted: save.clicked()
                                 Keys.onEscapePressed: root.naming = false }
                    VButton { text: qsTr("Cancel"); onClicked: root.naming = false }
                    VButton {
                        id: save
                        text: qsTr("Save")
                        primary: true
                        enabled: nameField.text.trim().length > 0
                        onClicked: {
                            root.library.createPlaylist(nameField.text, root.queue.urls())
                            root.app.act(qsTr("Playlist “%1” saved").arg(nameField.text.trim()), "")
                            root.naming = false
                        }
                    }
                }
            }
        }
    }

    FileDialog {
        id: addDialog
        title: qsTr("Add to queue")
        fileMode: FileDialog.OpenFiles
        onAccepted: root.player.enqueue(selectedFiles)
    }
}
