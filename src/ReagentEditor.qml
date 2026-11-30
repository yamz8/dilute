import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The reagent list behind the Molarity picker: rename, change a weight, add
// your own, or go back to the built-in list.
Popup {
    id: editor
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(560, parent.width - 48)
    height: Math.min(620, parent.height - 48)
    modal: true
    padding: 20
    Material.roundedScale: theme.radius
    background: Rectangle {
        color: theme.panel
        radius: theme.radius
        border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.12)
    }

    // A local copy, so saving one cell doesn't rebuild the list and steal focus
    // from the cell being tabbed into.
    ListModel { id: edits }
    function reload() {
        edits.clear()
        for (let i = 0; i < backend.reagents.length; ++i)
            edits.append({ name: backend.reagents[i].name, mw: backend.reagents[i].mwText })
    }
    function commit(index, name, mw) {
        if (index < 0 || index >= edits.count)
            return
        if (!backend.setReagent(index, name, mw))
            return
        edits.setProperty(index, "name", name)
        edits.setProperty(index, "mw", mw)
    }
    onOpened: reload()

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        Label { text: qsTr("Reagents"); font.pixelSize: 18; font.bold: true }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            model: edits
            ScrollBar.vertical: ScrollBar {}
            delegate: Item {
                id: row
                required property string name
                required property string mw
                required property int index
                width: list.width
                height: 48
                RowLayout {
                    anchors.fill: parent
                    anchors.rightMargin: 12
                    spacing: 8
                    TextField {
                        id: nameField
                        property bool acceptsSpace: true
                        Layout.fillWidth: true
                        text: row.name
                        selectByMouse: true
                        Material.roundedScale: theme.radius
                        onEditingFinished: if (text !== row.name) editor.commit(row.index, text, mwField.text)
                    }
                    TextField {
                        id: mwField
                        Layout.preferredWidth: 110
                        text: row.mw
                        placeholderText: "g/mol"
                        selectByMouse: true
                        inputMethodHints: Qt.ImhFormattedNumbersOnly
                        Material.roundedScale: theme.radius
                        onEditingFinished: if (text !== row.mw) editor.commit(row.index, nameField.text, text)
                    }
                    ToolButton {
                        text: "✕"
                        onClicked: {
                            backend.removeReagent(row.index)
                            edits.remove(row.index)
                        }
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Remove")
                    }
                }
            }
        }

        RowLayout {
            spacing: 8
            Button {
                text: qsTr("Add reagent")
                Material.roundedScale: theme.radius
                onClicked: {
                    backend.addReagent()
                    const added = backend.reagents[backend.reagents.length - 1]
                    edits.append({ name: added.name, mw: added.mwText })
                    list.positionViewAtEnd()
                }
            }
            Button {
                text: qsTr("Restore built-in list")
                flat: true
                Material.roundedScale: theme.radius
                onClicked: {
                    backend.resetReagents()
                    editor.reload()
                }
            }
            Item { Layout.fillWidth: true }
            Button {
                id: done
                text: qsTr("Done")
                highlighted: true
                Material.roundedScale: theme.radius
                onClicked: editor.close()
                contentItem: Label {
                    text: done.text
                    font: done.font
                    color: theme.accentForeground
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
}
