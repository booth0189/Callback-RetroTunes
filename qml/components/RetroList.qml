import QtQuick 2.0
import Sailfish.Silica 1.0
import "."

// Lijst in retro-stijl. Volledig te bedienen met toetsen én aanraking.
//   Omhoog/omlaag (of 2/8)  : selectie verplaatsen
//   OK / Enter / rechts     : openen
//   OK lang ingedrukt, Menu : opties
//   Terug / Esc / links     : terug
ListView {
    id: list

    property var items: []
    property string emptyText: ""
    property bool showCovers: false
    property bool allowBack: true
    property int rowHeight: Retro.rowHeight
    // Onderdeel boven de lijst dat je met omhoog bereikt
    property Item upTarget: null

    signal activated(int index, var item)
    signal optionsRequested(int index, var item)

    model: items
    focus: true
    clip: true
    currentIndex: 0
    highlightMoveDuration: 0
    highlightFollowsCurrentItem: true
    boundsBehavior: Flickable.StopAtBounds
    keyNavigationWraps: false

    function currentItem_() {
        return (currentIndex >= 0 && currentIndex < items.length) ? items[currentIndex] : null
    }

    function activateCurrent() {
        var it = currentItem_()
        if (it)
            activated(currentIndex, it)
    }

    function optionsCurrent() {
        var it = currentItem_()
        if (it)
            optionsRequested(currentIndex, it)
    }

    function goBack() {
        if (allowBack && pageStack.depth > 1)
            pageStack.pop()
    }

    function isDrillDown(it) {
        if (it.arrow === true)
            return true
        var k = it.kind
        return k === "artist" || k === "album" || k === "genre" || k === "playlist" || k === "folder" || k === "smart"
    }

    // OK lang ingedrukt = opties
    property bool okDown: false
    Timer {
        id: longPress
        interval: 600
        onTriggered: {
            list.okDown = false
            list.optionsCurrent()
        }
    }

    Keys.onPressed: {
        var k = event.key
        if (k === Qt.Key_Return || k === Qt.Key_Enter || k === Qt.Key_Select) {
            if (!event.isAutoRepeat) {
                okDown = true
                longPress.restart()
            }
            event.accepted = true
        } else if (k === Qt.Key_Right) {
            activateCurrent()
            event.accepted = true
        } else if (k === Qt.Key_Left || k === Qt.Key_Escape || k === Qt.Key_Backspace) {
            // Qt.Key_Back (de fysieke terugknop) staat hier bewust niet bij: Sailfish gaat bij het
            // loslaten zelf een scherm terug. Doen wij dat ook, dan telt één druk dubbel.
            if (!event.isAutoRepeat)
                goBack()
            event.accepted = true
        } else if (k === Qt.Key_Menu || k === Qt.Key_F1 || k === Qt.Key_Context1) {
            optionsCurrent()
            event.accepted = true
        } else if ((k === Qt.Key_Up || k === Qt.Key_2) && upTarget && currentIndex <= 0) {
            if (!event.isAutoRepeat)
                upTarget.forceActiveFocus()
            event.accepted = true
        } else if (k === Qt.Key_2) {
            decrementCurrentIndex()
            event.accepted = true
        } else if (k === Qt.Key_8) {
            incrementCurrentIndex()
            event.accepted = true
        } else if (k === Qt.Key_7 || k === Qt.Key_PageUp) {
            currentIndex = Math.max(0, currentIndex - Math.max(1, Math.floor(height / Retro.rowHeight) - 1))
            event.accepted = true
        } else if (k === Qt.Key_9 || k === Qt.Key_PageDown) {
            currentIndex = Math.min(count - 1, currentIndex + Math.max(1, Math.floor(height / Retro.rowHeight) - 1))
            event.accepted = true
        } else if (Player.handleKey(event)) {
            event.accepted = true
        }
    }

    Keys.onReleased: {
        var k = event.key
        if ((k === Qt.Key_Return || k === Qt.Key_Enter || k === Qt.Key_Select) && !event.isAutoRepeat) {
            if (okDown && longPress.running) {
                longPress.stop()
                okDown = false
                activateCurrent()
            }
            event.accepted = true
        }
    }

    delegate: Item {
        id: row
        width: list.width
        height: subtitleText.text !== "" ? Retro.rowHeightTall : list.rowHeight

        property bool selected: ListView.isCurrentItem && !(list.upTarget && list.upTarget.activeFocus)
        property bool playingThis: modelData.kind === "track" && modelData.path === queue.currentPath && Player.hasTrack
        property color textColor: selected ? Retro.bg : Retro.fg
        property color subColor: selected ? Retro.bg : Retro.dim

        Rectangle {
            anchors.fill: parent
            color: row.selected ? Retro.fg : "transparent"
        }

        Rectangle {
            id: thumb
            visible: list.showCovers && modelData.coverKey !== undefined
            anchors { left: parent.left; leftMargin: Retro.margin; verticalCenter: parent.verticalCenter }
            width: visible ? parent.height - Retro.margin : 0
            height: width
            color: Retro.bg
            border { color: row.selected ? Retro.bg : Retro.dim; width: 1 }
            Text {
                anchors.centerIn: parent
                visible: coverImg.status !== Image.Ready
                text: "♪"
                color: Retro.dim
                font { family: Retro.fontFamily; pixelSize: Retro.font }
            }
            Image {
                id: coverImg
                anchors.fill: parent
                anchors.margins: 1
                asynchronous: true
                fillMode: Image.PreserveAspectCrop
                sourceSize { width: width; height: height }
                source: thumb.visible ? Retro.coverSource(modelData.coverKey) : ""
                smooth: !Retro.retroCovers
            }
        }

        Column {
            anchors {
                left: thumb.visible ? thumb.right : parent.left
                leftMargin: Retro.margin
                right: trailing.left
                rightMargin: Retro.margin / 2
                verticalCenter: parent.verticalCenter
            }
            Text {
                width: parent.width
                text: (row.playingThis ? "♪ " : "") + (modelData.title || "")
                color: row.textColor
                font { family: Retro.fontFamily; pixelSize: Retro.font; bold: row.selected }
                elide: Text.ElideRight
                maximumLineCount: 1
            }
            Text {
                id: subtitleText
                width: parent.width
                text: modelData.subtitle || ""
                visible: text !== ""
                color: row.subColor
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
                elide: Text.ElideRight
                maximumLineCount: 1
            }
        }

        Text {
            id: trailing
            anchors { right: parent.right; rightMargin: Retro.margin; verticalCenter: parent.verticalCenter }
            color: row.textColor
            font { family: Retro.fontFamily; pixelSize: modelData.kind === "track" ? Retro.fontSmall : Retro.font; bold: true }
            text: modelData.value !== undefined ? modelData.value
                  : (list.isDrillDown(modelData) ? ">" : (modelData.durationText || ""))
        }

        MouseArea {
            anchors.fill: parent
            onClicked: {
                list.currentIndex = index
                list.forceActiveFocus()
                list.activated(index, modelData)
            }
            onPressAndHold: {
                list.currentIndex = index
                list.forceActiveFocus()
                list.optionsRequested(index, modelData)
            }
        }
    }

    // Retro schuifbalk
    Rectangle {
        visible: list.contentHeight > list.height
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
        width: Math.max(3, Math.round(4 * Retro.unit))
        color: "transparent"
        Rectangle {
            width: parent.width
            color: Retro.dim
            height: Math.max(Retro.rowHeight / 2, parent.height * list.height / Math.max(1, list.contentHeight))
            y: (parent.height - height) * Math.max(0, Math.min(1, list.contentY / Math.max(1, list.contentHeight - list.height)))
        }
    }

    Text {
        anchors.centerIn: parent
        width: parent.width - 4 * Retro.margin
        visible: list.count === 0 && list.emptyText !== ""
        text: list.emptyText
        color: Retro.dim
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
        font { family: Retro.fontFamily; pixelSize: Retro.font }
    }
}
