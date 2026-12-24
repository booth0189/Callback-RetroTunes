import QtQuick 2.6

// Eén regel tekst: gecentreerd als hij past, anders schuift hij langzaam heen en weer
Item {
    id: root
    property alias text: label.text
    property alias color: label.color
    property alias pixelSize: label.font.pixelSize
    property alias bold: label.font.bold
    property bool active: false
    readonly property real overflow: Math.max(0, label.implicitWidth - width)

    height: label.implicitHeight
    clip: true

    Text { id: label; x: root.overflow > 0 ? 0 : (root.width - implicitWidth) / 2 }

    SequentialAnimation {
        id: anim
        running: root.active && root.overflow > 0
        loops: Animation.Infinite
        onRunningChanged: if (!running) label.x = Qt.binding(function() { return root.overflow > 0 ? 0 : (root.width - label.implicitWidth) / 2 })
        PauseAnimation { duration: 1500 }
        NumberAnimation { target: label; property: "x"; from: 0; to: -root.overflow; duration: Math.max(500, root.overflow * 40) }
        PauseAnimation { duration: 1500 }
        NumberAnimation { target: label; property: "x"; to: 0; duration: Math.max(500, root.overflow * 40) }
    }
    onTextChanged: if (anim.running) anim.restart()
}
