import QtQuick 2.0
import "."

// Blokkige knop voor aanraakbediening.
Rectangle {
    id: button
    property alias text: label.text
    property int fontSize: Retro.fontLarge
    signal clicked()

    implicitWidth: Math.round(110 * Retro.unit)
    implicitHeight: Math.round(64 * Retro.unit)
    color: mouse.pressed ? Retro.fg : "transparent"
    border { color: Retro.fg; width: Retro.line }

    Text {
        id: label
        anchors.centerIn: parent
        color: mouse.pressed ? Retro.bg : Retro.fg
        font { family: Retro.fontFamily; pixelSize: button.fontSize; bold: true }
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        onClicked: button.clicked()
    }
}
