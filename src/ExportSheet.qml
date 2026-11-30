import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Dilute

// The recipe card as it will print, with PDF and SVG to save it as.
Popup {
    id: sheet
    property var card: ({})
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(560, parent.width - 48)
    height: Math.min(820, parent.height - 48)
    modal: true
    focus: true
    padding: 20
    Material.roundedScale: theme.radius
    background: Rectangle {
        color: theme.panel
        radius: theme.radius
        border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.12)
    }

    function show(card) {
        sheet.card = card
        open()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 14

        Label { text: qsTr("Recipe card"); font.pixelSize: 18; font.bold: true }
        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: cardView.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            CardView {
                id: cardView
                width: parent.width
                height: Math.max(1, width * 595.28 / 419.53 * Math.max(1, pageCount))
                card: sheet.card || ({})
            }
            ScrollBar.vertical: ScrollBar {}
        }
        RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Button {
                text: qsTr("Cancel")
                flat: true
                Material.roundedScale: theme.radius
                onClicked: sheet.close()
            }
            Button {
                text: qsTr("Save SVG")
                Material.roundedScale: theme.radius
                onClicked: { backend.exportCard(sheet.card, "svg"); sheet.close() }
            }
            Button {
                id: savePdf
                text: qsTr("Save PDF")
                highlighted: true
                Material.roundedScale: theme.radius
                onClicked: { backend.exportCard(sheet.card, "pdf"); sheet.close() }
                // A highlighted caption ignores Material.foreground, so it has to
                // be drawn in the color that reads on this accent.
                contentItem: Label {
                    text: savePdf.text
                    font: savePdf.font
                    color: theme.accentForeground
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
}
