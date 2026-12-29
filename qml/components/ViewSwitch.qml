import QtQuick 2.0
import "."
import "../i18n"

// Balkje boven de albums: kies tussen lijst en raster.
//   Links / rechts   : lijst of raster
//   OK               : wisselen
//   Omlaag           : naar de albums
//   Esc              : terug
FocusScope {
    id: root

    signal leave()

    height: Math.round(44 * Retro.unit)

    function choose(grid) {
        if (Retro.albumGrid !== grid)
            Retro.albumGridSetting.value = grid
    }

    Keys.onPressed: {
        var k = event.key
        event.accepted = true
        if (k === Qt.Key_Left) {
            choose(false)
        } else if (k === Qt.Key_Right) {
            choose(true)
        } else if (k === Qt.Key_Return || k === Qt.Key_Enter || k === Qt.Key_Select) {
            if (!event.isAutoRepeat)
                choose(!Retro.albumGrid)
        } else if (k === Qt.Key_Down || k === Qt.Key_8) {
            leave()
        } else if (k === Qt.Key_Up || k === Qt.Key_2) {
            // Hoger kan niet
        } else if (k === Qt.Key_Escape || k === Qt.Key_Backspace) {
            // Qt.Key_Back staat hier bewust niet bij, zie RetroList
            if (!event.isAutoRepeat && pageStack.depth > 1)
                pageStack.pop()
        } else {
            event.accepted = Player.handleKey(event)
        }
    }

    Row {
        anchors { fill: parent; margins: Math.round(5 * Retro.unit) }
        spacing: Math.round(6 * Retro.unit)
        Repeater {
            model: 2
            Rectangle {
                id: option
                readonly property bool isGrid: index === 1
                readonly property bool chosen: Retro.albumGrid === isGrid
                // Gekozen = felle rand en tekst; gevuld als het balkje aan de beurt is
                readonly property bool filled: chosen && root.activeFocus
                width: (parent.width - parent.spacing) / 2
                height: parent.height
                color: filled ? Retro.fg : "transparent"
                border { color: option.chosen ? Retro.fg : Retro.dim; width: Retro.line }
                Text {
                    anchors.centerIn: parent
                    text: option.isGrid ? Lang.t("Raster", "Grid") : Lang.t("Lijst", "List")
                    color: option.filled ? Retro.bg : (option.chosen ? Retro.fg : Retro.dim)
                    font { family: Retro.fontFamily; pixelSize: Retro.fontSmall; bold: true }
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        root.choose(option.isGrid)
                        root.leave()
                    }
                }
            }
        }
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 1
        color: Retro.dim
    }
}
