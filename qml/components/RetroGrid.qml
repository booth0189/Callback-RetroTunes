import QtQuick 2.0
import Sailfish.Silica 1.0
import "."

// Albums als raster: drie hoezen naast elkaar, met onderin de naam van het gekozen album.
//   Pijltjes (of 2/8)       : selectie verplaatsen
//   OK / Enter              : openen
//   OK lang ingedrukt, Menu : opties
//   Links op het eerste album, Esc : terug
Item {
    id: root

    property var items: []
    property alias currentIndex: grid.currentIndex
    readonly property int columns: 3
    readonly property var current: currentIndex >= 0 && currentIndex < items.length ? items[currentIndex] : null

    // Gekozen album dat terugkomt als de albums opnieuw geladen zijn
    property int savedIndex: 0

    // Onderdeel boven het raster dat je met omhoog bereikt
    property Item upTarget: null

    signal moved(int index)
    signal activated(int index, var item)
    signal optionsRequested(int index, var item)

    function select(index) {
        grid.currentIndex = Math.max(0, Math.min(items.length - 1, index))
        moved(grid.currentIndex)
    }
    function goBack() {
        if (pageStack.depth > 1)
            pageStack.pop()
    }

    // OK lang ingedrukt = opties
    property bool okDown: false
    Timer {
        id: longPress
        interval: 600
        onTriggered: {
            root.okDown = false
            if (root.current)
                root.optionsRequested(root.currentIndex, root.current)
        }
    }

    Keys.onPressed: {
        var k = event.key
        var page = Math.max(1, Math.floor(grid.height / grid.cellHeight)) * columns
        event.accepted = true
        if (k === Qt.Key_Return || k === Qt.Key_Enter || k === Qt.Key_Select) {
            if (!event.isAutoRepeat) {
                okDown = true
                longPress.restart()
            }
        } else if (k === Qt.Key_Right) {
            select(currentIndex + 1)
        } else if (k === Qt.Key_Left) {
            if (currentIndex > 0)
                select(currentIndex - 1)
            else if (!event.isAutoRepeat)
                goBack()
        } else if (k === Qt.Key_Up || k === Qt.Key_2) {
            if (currentIndex >= columns)
                select(currentIndex - columns)
            else if (upTarget && !event.isAutoRepeat)
                upTarget.forceActiveFocus()
        } else if (k === Qt.Key_Down || k === Qt.Key_8) {
            // Naar de laatste rij, ook als die korter is
            if (Math.floor(currentIndex / columns) < Math.floor((items.length - 1) / columns))
                select(currentIndex + columns)
        } else if (k === Qt.Key_7 || k === Qt.Key_PageUp) {
            select(currentIndex - page)
        } else if (k === Qt.Key_9 || k === Qt.Key_PageDown) {
            select(currentIndex + page)
        } else if (k === Qt.Key_Escape || k === Qt.Key_Backspace) {
            // Qt.Key_Back staat hier bewust niet bij, zie RetroList
            if (!event.isAutoRepeat)
                goBack()
        } else if (k === Qt.Key_Menu || k === Qt.Key_F1 || k === Qt.Key_Context1) {
            if (current)
                optionsRequested(currentIndex, current)
        } else {
            event.accepted = Player.handleKey(event)
        }
    }

    Keys.onReleased: {
        var k = event.key
        if ((k === Qt.Key_Return || k === Qt.Key_Enter || k === Qt.Key_Select) && !event.isAutoRepeat) {
            if (okDown && longPress.running) {
                longPress.stop()
                okDown = false
                if (current)
                    activated(currentIndex, current)
            }
            event.accepted = true
        }
    }

    GridView {
        id: grid
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: bar.top }
        model: root.items
        clip: true
        onCountChanged: if (count > 0) {
            currentIndex = Math.max(0, Math.min(count - 1, root.savedIndex))
            positionViewAtIndex(currentIndex, GridView.Contain)
        }
        currentIndex: 0
        cellWidth: Math.floor(width / root.columns)
        cellHeight: cellWidth
        highlightMoveDuration: 0
        highlightFollowsCurrentItem: true
        boundsBehavior: Flickable.StopAtBounds
        keyNavigationWraps: false

        delegate: Item {
            id: cell
            width: grid.cellWidth
            height: grid.cellHeight
            property bool selected: GridView.isCurrentItem && !(root.upTarget && root.upTarget.activeFocus)

            Rectangle {
                anchors.fill: parent
                color: cell.selected ? Retro.fg : "transparent"
            }
            Rectangle {
                anchors { fill: parent; margins: Math.round(6 * Retro.unit) }
                color: Retro.bg
                border { color: Retro.dim; width: 1 }
                Text {
                    anchors { fill: parent; margins: Math.round(6 * Retro.unit) }
                    visible: cover.status !== Image.Ready
                    text: modelData.title || ""
                    color: Retro.fg
                    font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
                    wrapMode: Text.Wrap
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                Image {
                    id: cover
                    anchors { fill: parent; margins: 1 }
                    asynchronous: true
                    fillMode: Image.PreserveAspectCrop
                    sourceSize { width: width; height: height }
                    source: modelData.coverKey ? Retro.coverSource(modelData.coverKey) : ""
                    smooth: !Retro.retroCovers
                }
            }
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    grid.currentIndex = index
                    root.forceActiveFocus()
                    root.activated(index, modelData)
                }
                onPressAndHold: {
                    grid.currentIndex = index
                    root.forceActiveFocus()
                    root.optionsRequested(index, modelData)
                }
            }
        }

        // Retro schuifbalk
        Rectangle {
            visible: grid.contentHeight > grid.height
            anchors.right: parent.right
            width: Math.max(3, Math.round(4 * Retro.unit))
            color: Retro.dim
            height: Math.max(Retro.rowHeight / 2, grid.height * grid.height / Math.max(1, grid.contentHeight))
            y: (grid.height - height) * Math.max(0, Math.min(1, grid.contentY / Math.max(1, grid.contentHeight - grid.height)))
        }
    }

    Item {
        id: bar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: Retro.rowHeightTall
        Rectangle {
            anchors { left: parent.left; right: parent.right; top: parent.top }
            height: Retro.line
            color: Retro.fg
        }
        Column {
            anchors { left: parent.left; right: parent.right; margins: Retro.margin; verticalCenter: parent.verticalCenter }
            Text {
                width: parent.width
                text: root.current ? root.current.title || "" : ""
                color: Retro.fg
                font { family: Retro.fontFamily; pixelSize: Retro.font; bold: true }
                elide: Text.ElideRight
            }
            Text {
                width: parent.width
                visible: text !== ""
                text: root.current ? root.current.subtitle || "" : ""
                color: Retro.dim
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
                elide: Text.ElideRight
            }
        }
    }
}
