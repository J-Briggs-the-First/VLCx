import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VLCx

// One setting: label, ⓘ with its description (brief §9: "every setting has an info icon"), a note
// when it doesn't apply immediately, and the control for its type.
ColumnLayout {
    id: root

    required property var setting          // an entry from AppSettings.settings()
    required property var window           // SettingsWindow: browse dialogs, actions
    property bool showCategory: false      // in search results

    readonly property var value: AppSettings.values[setting.key]
    readonly property string applies: setting.applies === "restart" ? qsTr("Playback restarts for a moment, at the same place")
                                    : setting.applies === "start" ? qsTr("Applies next time VLCx starts")
                                    : setting.applies === "nextItem" ? qsTr("Applies to the next item you open") : ""
    function set(v) { AppSettings.set(setting.key, v) }
    // Segmented buttons only for a few short choices (Dark | Light | System); otherwise a dropdown.
    readonly property bool segmented: setting.type === "choice" && setting.choices.length <= 3
                                      && setting.choices.every(c => c.label.length <= 12)

    Layout.fillWidth: true
    spacing: 6

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        ColumnLayout {
            spacing: 1
            RowLayout {
                spacing: 6
                Label {
                    text: root.setting.label
                    color: Theme.text
                    font.pixelSize: Theme.fontBody + 1
                }
                Icon {
                    name: "info"
                    size: 15
                    color: infoHover.hovered ? Theme.textStrong : Theme.textMuted
                    HoverHandler { id: infoHover }
                    ToolTip.visible: infoHover.hovered
                    ToolTip.text: root.setting.description
                    ToolTip.delay: 200
                    Accessible.name: root.setting.description
                }
            }
            Label {
                visible: root.showCategory
                text: root.setting.categoryLabel + "  ›  " + root.setting.section
                color: Theme.accent
                font.pixelSize: Theme.fontCaption
            }
            Label {
                visible: root.applies.length > 0
                text: root.applies
                color: Theme.textMuted
                font.pixelSize: Theme.fontCaption
            }
        }

        Item { Layout.fillWidth: true }   // controls line up on the right, as in the Figma frame

        // ---- Controls by type
        VToggle {
            visible: root.setting.type === "bool"
            checked: root.value === true
            onToggled: root.set(checked)
            Accessible.name: root.setting.label
        }
        ChipGroup {   // up to three choices: segmented, like the Theme control in the Figma frame
            visible: root.segmented
            Layout.preferredWidth: 330
            Layout.fillWidth: false
            columns: Math.max(1, root.setting.choices ? root.setting.choices.length : 1)
            model: root.setting.choices || []
            current: root.value
            onPicked: (v) => root.set(v)
        }
        VComboBox {
            visible: root.setting.type === "choice" && !root.segmented
            implicitWidth: 330
            model: root.setting.choices || []
            textRole: "label"
            currentIndex: (root.setting.choices || []).findIndex(c => c.value === root.value)
            onActivated: (i) => root.set(root.setting.choices[i].value)
            Accessible.name: root.setting.label
        }
        Row {   // accent swatches
            visible: root.setting.type === "accent"
            spacing: 6
            Repeater {
                model: root.setting.type === "accent" ? root.setting.choices : []
                delegate: AbstractButton {
                    id: swatch
                    required property var modelData
                    readonly property bool chosen: root.value === modelData.value
                    width: 32; height: 32
                    focusPolicy: Qt.TabFocus
                    Accessible.name: modelData.label
                    ToolTip.visible: hovered
                    ToolTip.text: modelData.label
                    hoverEnabled: true
                    onClicked: root.set(modelData.value)
                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: swatch.chosen ? Theme.softOf(Theme.accents[swatch.modelData.value]) : "transparent"
                        border.width: swatch.visualFocus ? 2 : 0
                        border.color: Theme.textStrong
                        Rectangle {
                            anchors.centerIn: parent
                            width: 20; height: 20
                            radius: 3
                            color: Theme.accents[swatch.modelData.value]
                        }
                    }
                }
            }
        }
        RowLayout {   // number with unit and −/+
            visible: root.setting.type === "int"
            spacing: 4
            IconButton {
                iconName: "minus"
                tip: qsTr("Less")
                enabled: root.value > root.setting.min
                onClicked: root.set(Math.max(root.setting.min, root.value - root.setting.step))
            }
            VTextField {
                implicitWidth: 90
                implicitHeight: 32
                horizontalAlignment: Text.AlignRight
                text: activeFocus ? text : String(root.value)
                validator: IntValidator { bottom: root.setting.min || 0; top: root.setting.max || 0 }
                onAccepted: { root.set(parseInt(text)); focus = false }
                onActiveFocusChanged: if (activeFocus) { text = String(root.value); selectAll() }
            }
            Label { text: root.setting.unit || ""; color: Theme.textMuted; font.pixelSize: Theme.fontBody; Layout.preferredWidth: 22 }
            IconButton {
                iconName: "plus"
                tip: qsTr("More")
                enabled: root.value < root.setting.max
                onClicked: root.set(Math.min(root.setting.max, root.value + root.setting.step))
            }
        }
        VTextField {
            visible: root.setting.type === "text"
            implicitWidth: 330
            implicitHeight: 32
            text: root.value || ""
            placeholderText: qsTr("Not set")
            onEditingFinished: root.set(text)
        }
        RowLayout {   // path + Browse
            visible: root.setting.type === "path"
            spacing: 6
            VTextField {
                implicitWidth: 330
                implicitHeight: 32
                text: root.value || ""
                placeholderText: qsTr("Next to the original")
                onEditingFinished: root.set(text)
            }
            VButton { text: qsTr("Browse…"); onClicked: root.window.browse(root.setting.key) }
        }
        VButton {
            visible: root.setting.type === "action" || root.setting.type === "shortcuts"
            text: root.window.actionText(root.setting.key)
            onClicked: root.window.runAction(root.setting.key)
        }
    }

    // ---- Library folders
    ColumnLayout {
        Layout.fillWidth: true
        visible: root.setting.type === "folders"
        spacing: 4
        Repeater {
            model: root.setting.type === "folders" ? root.window.library.roots : []
            delegate: RowLayout {
                required property var modelData
                Layout.fillWidth: true
                spacing: 10
                Icon { name: modelData.kind === "music" ? "music" : "video"; size: 18; color: Theme.text }
                Label { Layout.fillWidth: true; text: modelData.path; elide: Text.ElideMiddle; color: Theme.textStrong; font.pixelSize: Theme.fontBody }
                Label { text: qsTr("%n item(s)", "", modelData.count); color: Theme.textMuted; font.pixelSize: Theme.fontCaption }
                IconButton { iconName: "close"; tip: qsTr("Remove from the library (files are not deleted)"); onClicked: root.window.library.removeRoot(modelData.path) }
            }
        }
        RowLayout {
            spacing: 6
            VButton { text: qsTr("Add a video folder…"); onClicked: root.window.app.addLibraryFolder("video") }
            VButton { text: qsTr("Add a music folder…"); onClicked: root.window.app.addLibraryFolder("music") }
            VButton { text: qsTr("Check folders now"); enabled: !root.window.library.scanning; onClicked: root.window.library.rescan() }
        }
    }

    // ---- Built-in modules (read only)
    Flow {
        Layout.fillWidth: true
        visible: root.setting.type === "modules"
        spacing: 4
        Repeater {
            model: root.setting.type === "modules" ? root.window.player.availableModules() : []
            delegate: Rectangle {
                required property var modelData
                width: moduleLabel.implicitWidth + 16
                height: 24
                radius: Theme.radiusSm
                color: Theme.raised
                Label {
                    id: moduleLabel
                    anchors.centerIn: parent
                    text: modelData.label + (modelData.kind === "audio" ? "  ♪" : "")
                    color: Theme.text
                    font.pixelSize: Theme.fontCaption
                }
            }
        }
    }
}
