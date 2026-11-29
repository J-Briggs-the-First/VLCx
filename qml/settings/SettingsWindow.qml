import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import VLCx

// Settings (brief §9, "Settings - global.png"): search and categories on the left (App, Media,
// System), the category on the right. Each page lists the basic settings by section, then
// "Advanced options ›" for the rest, instead of separate "simple" and "all" settings trees.
Popup {
    id: root

    required property var app
    required property VlcPlayer player
    required property Library library
    property string category: "general"
    property bool showAdvanced: false
    property string query: ""

    readonly property var categories: AppSettings.categories
    readonly property var all: AppSettings.settings(category)
    readonly property var basic: all.filter(s => !s.advanced)
    readonly property var advanced: all.filter(s => s.advanced)
    readonly property var results: query.length > 1 ? AppSettings.search(query) : []
    readonly property string categoryLabel: (categories.find(c => c.id === category) || {}).label || ""

    // Actions and browse dialogs used by the rows.
    function actionText(key) {
        return ({ privacy_clearHistory: qsTr("Clear"), privacy_clearRecent: qsTr("Clear"), privacy_clearThumbnails: qsTr("Clear"),
                  controls_shortcuts: qsTr("Open…"), subtitles_style: qsTr("Open sidebar"),
                  library_spotify: app.spotify.state === "connected" ? qsTr("Connected as %1…").arg(app.spotify.userName) : qsTr("Connect…") })[key] || qsTr("Open")
    }
    function runAction(key) {
        switch (key) {
        case "privacy_clearHistory": library.clearHistory(); app.act(qsTr("Watch history cleared"), ""); break
        case "privacy_clearRecent": player.clearRecent(); app.act(qsTr("Recent media cleared"), ""); break
        case "privacy_clearThumbnails": app.act(qsTr("%n thumbnail(s) deleted", "", library.clearThumbnails()), ""); break
        case "controls_shortcuts": app.openShortcuts(); break
        case "subtitles_style": close(); app.openSidebar("subtitles"); break
        case "library_spotify": close(); app.openSpotify(); break
        }
    }
    function browse(key) {
        browseKey = key
        if (key === "general_logFile") fileDialog.open(); else folderDialog.open()
    }
    property string browseKey: ""

    function go(cat) {
        category = cat
        showAdvanced = false
        searchField.text = ""
        flick.contentY = 0
    }

    modal: true
    focus: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(1080, (parent ? parent.width : 1080) - 48)
    height: Math.min(760, (parent ? parent.height : 760) - 40)
    padding: 0
    closePolicy: Popup.CloseOnEscape
    Overlay.modal: Rectangle { color: "#99000000" }
    onAboutToShow: { searchField.text = ""; showAdvanced = false }

    background: Rectangle { color: Theme.base; radius: Theme.radiusLg; border.color: Theme.border }

    FolderDialog {
        id: folderDialog
        title: qsTr("Choose a folder")
        onAccepted: AppSettings.set(root.browseKey, AppUtils.localPath(selectedFolder))
    }
    FileDialog {
        id: fileDialog
        title: qsTr("Log file")
        fileMode: FileDialog.SaveFile
        onAccepted: AppSettings.set(root.browseKey, AppUtils.localPath(selectedFile))
    }

    contentItem: RowLayout {
        spacing: 0

        // ---- Left: search + categories
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 250
            color: Theme.surface
            radius: Theme.radiusLg
            Rectangle { anchors { right: parent.right; top: parent.top; bottom: parent.bottom } width: Theme.radiusLg; color: Theme.surface }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 2

                VTextField {
                    id: searchField
                    Layout.fillWidth: true
                    Layout.bottomMargin: 8
                    leftPadding: 34
                    placeholderText: qsTr("Search settings")
                    onTextChanged: root.query = text.trim()
                    Icon { anchors.verticalCenter: parent.verticalCenter; x: 10; name: "search"; size: 15; color: Theme.textMuted }
                }

                Repeater {
                    model: root.categories
                    delegate: ColumnLayout {
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        spacing: 2
                        Label {   // group heading: App, Media, System
                            visible: index === 0 || root.categories[index - 1].group !== modelData.group
                            Layout.topMargin: index === 0 ? 0 : 10
                            Layout.leftMargin: 10
                            text: modelData.group
                            color: Theme.textMuted
                            font.pixelSize: Theme.fontCaption
                        }
                        AbstractButton {
                            id: nav
                            readonly property bool current: root.category === nav.parent.modelData.id && root.query.length < 2
                            Layout.fillWidth: true
                            implicitHeight: 36
                            hoverEnabled: true
                            focusPolicy: Qt.TabFocus
                            Accessible.name: nav.parent.modelData.label
                            onClicked: root.go(nav.parent.modelData.id)
                            background: Rectangle {
                                radius: Theme.radiusSm
                                color: nav.current ? Theme.raised : (nav.hovered ? Qt.lighter(Theme.surface, 1.2) : "transparent")
                                border.width: nav.visualFocus ? 2 : 0
                                border.color: Theme.accent
                            }
                            contentItem: RowLayout {
                                spacing: 12
                                Icon { Layout.leftMargin: 8; name: nav.parent.modelData.icon; size: 18
                                       color: nav.current ? Theme.accent : Theme.text; accentColor: Theme.accent }
                                Label { Layout.fillWidth: true; text: nav.parent.modelData.label
                                        color: nav.current ? Theme.textStrong : Theme.text; font.pixelSize: Theme.fontBody }
                            }
                        }
                    }
                }
                Item { Layout.fillHeight: true }
            }
        }

        // ---- Right: the category (or search results)
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            RowLayout {
                Layout.fillWidth: true
                Layout.margins: 20
                Layout.bottomMargin: 8
                Label {
                    Layout.fillWidth: true
                    text: root.query.length > 1 ? qsTr("Results for “%1”").arg(root.query) : root.categoryLabel
                    color: Theme.textStrong
                    font.pixelSize: Theme.fontTitle
                }
                VButton {
                    visible: root.query.length < 2
                    text: qsTr("Reset this page")
                    onClicked: AppSettings.resetCategory(root.category)
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Put every setting on this page back to its default")
                }
                IconButton { iconName: "close"; tip: qsTr("Close") + "  ·  Esc"; onClicked: root.close() }
            }

            Flickable {
                id: flick
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentHeight: page.implicitHeight + 40
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}

                ColumnLayout {
                    id: page
                    x: 24
                    width: flick.width - 48
                    spacing: 0

                    // Search results
                    Label {
                        visible: root.query.length > 1 && root.results.length === 0
                        Layout.topMargin: 20
                        text: qsTr("No setting matches “%1”").arg(root.query)
                        color: Theme.textMuted
                        font.pixelSize: Theme.fontHeader
                    }
                    Repeater {
                        model: root.query.length > 1 ? root.results : []
                        delegate: SettingRow {
                            required property var modelData
                            Layout.topMargin: 14
                            setting: modelData
                            window: root
                            showCategory: true
                        }
                    }

                    // Basic settings, grouped by section
                    Repeater {
                        model: root.query.length > 1 ? [] : root.basic
                        delegate: ColumnLayout {
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            spacing: 0
                            Label {
                                visible: index === 0 || root.basic[index - 1].section !== modelData.section
                                Layout.topMargin: index === 0 ? 4 : 26
                                Layout.bottomMargin: 6
                                text: modelData.section
                                color: Theme.textStrong
                                font.pixelSize: Theme.fontHeader + 2
                                font.weight: Font.Medium
                            }
                            SettingRow { Layout.topMargin: 10; setting: modelData; window: root }
                        }
                    }

                    // Advanced options ›
                    AbstractButton {
                        visible: root.query.length < 2 && root.advanced.length > 0
                        Layout.fillWidth: true
                        Layout.topMargin: 28
                        implicitHeight: 44
                        hoverEnabled: true
                        focusPolicy: Qt.TabFocus
                        onClicked: root.showAdvanced = !root.showAdvanced
                        background: Rectangle { radius: Theme.radiusSm; color: parent.hovered ? Theme.raised : Qt.darker(Theme.raised, 1.1)
                                                border.width: parent.visualFocus ? 2 : 0; border.color: Theme.accent }
                        contentItem: Item {
                            Row {
                                anchors.centerIn: parent
                                spacing: 8
                                Label { text: root.showAdvanced ? qsTr("Hide advanced options") : qsTr("Advanced options")
                                        color: Theme.text; font.pixelSize: Theme.fontBody + 1 }
                                Icon { anchors.verticalCenter: parent.verticalCenter; name: "chevron"; size: 14; color: Theme.text
                                       rotation: root.showAdvanced ? 90 : 0 }
                            }
                        }
                    }
                    Repeater {
                        model: root.query.length < 2 && root.showAdvanced ? root.advanced : []
                        delegate: ColumnLayout {
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            spacing: 0
                            Label {
                                visible: index === 0 || root.advanced[index - 1].section !== modelData.section
                                Layout.topMargin: 22
                                Layout.bottomMargin: 6
                                text: modelData.section
                                color: Theme.textStrong
                                font.pixelSize: Theme.fontHeader + 2
                                font.weight: Font.Medium
                            }
                            SettingRow { Layout.topMargin: 10; setting: modelData; window: root }
                        }
                    }
                }
            }
        }
    }
}
