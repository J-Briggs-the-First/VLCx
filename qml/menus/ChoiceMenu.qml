import QtQml
import QtQuick
import QtQuick.Controls
import VLCx

// A sub-menu listing choices from a model (tracks, devices, speeds, ratios, recent files).
// The selected choice shows an accent tick. Static items declared inside come after the choices.
VMenu {
    id: root

    property var model: []
    property var currentValue
    property string valueRole: "id"       // for object models
    property string textRole: "name"
    property var textFor: null            // optional function(entry) → label
    property string emptyText: ""         // shown (disabled) when the model is empty
    signal chosen(var value)

    function valueOf(entry) { return (entry !== null && typeof entry === "object") ? entry[valueRole] : entry }
    function labelOf(entry) {
        if (textFor) return textFor(entry)
        return (entry !== null && typeof entry === "object") ? String(entry[textRole]) : String(entry)
    }
    function indexOfItem(item) {
        for (let i = 0; i < count; ++i)
            if (itemAt(i) === item) return i
        return -1
    }

    VMenuItem {
        id: emptyItem
        text: root.emptyText
        enabled: false
        visible: root.emptyText.length > 0 && (!root.model || root.model.length === 0)
        height: visible ? implicitHeight : 0
    }

    Instantiator {
        model: root.model
        delegate: VMenuItem {
            required property var modelData
            text: root.labelOf(modelData)
            selected: root.currentValue !== undefined && root.valueOf(modelData) === root.currentValue
            onTriggered: root.chosen(root.valueOf(modelData))
        }
        // takeItem (not removeItem): the Instantiator owns and destroys its objects.
        onObjectAdded: (index, object) => root.insertItem(index, object)
        onObjectRemoved: (index, object) => {
            const at = root.indexOfItem(object)
            if (at >= 0) root.takeItem(at)
        }
    }
}
