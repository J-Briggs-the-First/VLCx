import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// Bottom of the sidebar ("Default Preset ⌃" in "Subtitles.png"). A preset saves the sidebar's settings
// (delays, languages, speed, equalizer, picture, geometry, subtitle style) and can be tied to a show's
// folder so every episode in it starts that way (brief §5).
Rectangle {
    id: root

    required property var app          // Main: activePreset, applyPreset(), captureAll(), presets
    required property VlcPlayer player
    required property PresetStore presets

    property bool naming: false
    readonly property string linkedFolder: player.hasMedia ? presets.linkedFolder(player.currentUrl) : ""
    readonly property string thisFolder: player.hasMedia ? presets.folderFor(player.currentUrl) : ""

    function folderLabel(path) { return path.split("/").filter(p => p.length > 0).slice(-1)[0] || path }

    implicitHeight: column.implicitHeight + 24
    color: Theme.video

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            visible: !root.naming
            VComboBox {
                id: picker
                Layout.fillWidth: true
                model: [qsTr("No preset")].concat(root.presets.names)
                currentIndex: Math.max(0, root.presets.names.indexOf(root.app.activePreset) + 1)
                displayText: root.app.activePreset === "" ? qsTr("No preset") : qsTr("Preset: %1").arg(root.app.activePreset)
                onActivated: (i) => {
                    if (i === 0) root.app.activePreset = ""
                    else root.app.applyPreset(root.presets.names[i - 1], false)
                }
            }
            IconButton {
                iconName: "plus"
                tip: qsTr("Save these settings as a preset")
                onClicked: { root.naming = true; nameField.text = root.app.activePreset || (root.thisFolder ? root.folderLabel(root.thisFolder) : ""); nameField.forceActiveFocus(); nameField.selectAll() }
            }
            IconButton {
                iconName: "close"
                tip: qsTr("Delete this preset")
                enabled: root.app.activePreset !== ""
                onClicked: {
                    const name = root.app.activePreset
                    root.presets.remove(name)
                    root.app.activePreset = ""
                    root.app.act(qsTr("Preset “%1” deleted").arg(name), "")
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            visible: root.naming
            VTextField {
                id: nameField
                Layout.fillWidth: true
                placeholderText: qsTr("Preset name")
                onAccepted: saveButton.clicked()
                Keys.onEscapePressed: root.naming = false
            }
            VButton { text: qsTr("Cancel"); onClicked: root.naming = false }
            VButton {
                id: saveButton
                text: qsTr("Save")
                primary: true
                enabled: nameField.text.trim().length > 0
                onClicked: {
                    const name = nameField.text.trim()
                    root.presets.save(name, root.app.captureAll())
                    root.app.activePreset = name
                    root.naming = false
                    root.app.act(qsTr("Preset “%1” saved").arg(name), "")
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.thisFolder.length > 0 && !root.naming
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: root.linkedFolder ? Theme.text : Theme.textMuted
                font.pixelSize: Theme.fontCaption
                text: root.linkedFolder
                    ? qsTr("Used for everything in “%1”").arg(root.folderLabel(root.linkedFolder))
                    : qsTr("Use this preset for everything in “%1”").arg(root.folderLabel(root.thisFolder))
            }
            VToggle {
                checked: root.linkedFolder.length > 0
                enabled: root.app.activePreset !== "" || root.linkedFolder.length > 0
                onToggled: {
                    if (checked) root.presets.assignFolder(root.player.currentUrl, root.app.activePreset)
                    else root.presets.unassignFolder(root.player.currentUrl)
                }
            }
        }

        // "Open Advanced Settings" at the foot of "Subtitles.png"
        AbstractButton {
            id: advancedLink
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: advancedRow.implicitWidth
            implicitHeight: advancedRow.implicitHeight + 4
            hoverEnabled: true
            onClicked: root.app.openSettings("")
            Accessible.name: qsTr("Open Settings")
            contentItem: Row {
                id: advancedRow
                spacing: 6
                Icon { name: "settings"; size: 14; color: advancedLink.hovered ? Theme.textStrong : Theme.textMuted; anchors.verticalCenter: parent.verticalCenter }
                Label {
                    text: qsTr("Open Settings") + "   " + Hotkeys.labels.settings
                    color: advancedLink.hovered ? Theme.textStrong : Theme.textMuted
                    font.pixelSize: Theme.fontCaption
                }
            }
        }
    }
}
