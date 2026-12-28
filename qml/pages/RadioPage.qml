import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

// FM-radio.
//   OK            : aan / uit   (OK lang of Menu = opties)
//   links/rechts  : 0,1 MHz lager / hoger, ingedrukt houden = volgende zender zoeken
//   omhoog/omlaag : vorige / volgende opgeslagen zender
//   1 t/m 9       : opgeslagen zender kiezen, ingedrukt houden = hier opslaan
//   * opslaan onder het eerste vrije nummer, # alle zenders zoeken
RetroPage {
    id: page
    pageTitle: Lang.t("FM-radio", "FM radio")
    focusTarget: keyCatcher

    readonly property bool isRadio: true
    readonly property var fm: Player.fm

    function openOptions(station) {
        pageStack.push(Qt.resolvedUrl("RadioOptionsPage.qml"), { station: station || null })
    }
    function openScan() {
        pageStack.push(Qt.resolvedUrl("RadioScanPage.qml"))
    }

    onStatusChanged: if (status !== PageStatus.Active) keyCatcher.cancel()

    Item {
        id: keyCatcher
        anchors.fill: parent
        focus: true

        // De toets die nu ingedrukt is; lang ingedrukt doet iets anders dan kort
        property int downKey: 0
        function cancel() {
            downKey = 0
            holdTimer.stop()
        }
        function isOk(k) {
            return k === Qt.Key_Return || k === Qt.Key_Enter || k === Qt.Key_Select
        }
        function isDigit(k) {
            return k >= Qt.Key_1 && k <= Qt.Key_9
        }
        function held(k) {
            if (isOk(k))
                page.openOptions()
            else if (k === Qt.Key_Left || k === Qt.Key_Right)
                page.fm.seek(k === Qt.Key_Right ? 1 : -1)
            else
                page.fm.save(page.fm.freq, k - Qt.Key_0)
        }
        function tapped(k) {
            if (isOk(k))
                page.fm.toggle()
            else if (k === Qt.Key_Left || k === Qt.Key_Right)
                page.fm.step(k === Qt.Key_Right ? 1 : -1)
            else
                page.fm.recall(k - Qt.Key_0)
        }
        Timer {
            id: holdTimer
            interval: 600
            onTriggered: {
                var k = keyCatcher.downKey
                keyCatcher.downKey = 0
                keyCatcher.held(k)
            }
        }

        Keys.onPressed: {
            var k = event.key
            event.accepted = true
            if (isOk(k) || isDigit(k) || k === Qt.Key_Left || k === Qt.Key_Right) {
                if (!event.isAutoRepeat) {
                    downKey = k
                    holdTimer.restart()
                }
            } else if (k === Qt.Key_Up) {
                page.fm.stepStation(-1)
            } else if (k === Qt.Key_Down) {
                page.fm.stepStation(1)
            } else if (k === Qt.Key_Asterisk) {
                if (!event.isAutoRepeat)
                    page.fm.save(page.fm.freq, 0)
            } else if (k === Qt.Key_NumberSign) {
                if (!event.isAutoRepeat)
                    page.openScan()
            } else if (k === Qt.Key_Escape || k === Qt.Key_Backspace) {
                // Qt.Key_Back handelt Sailfish zelf af, zie RetroList.qml
                if (!event.isAutoRepeat)
                    pageStack.pop()
            } else if (k === Qt.Key_Menu || k === Qt.Key_F1 || k === Qt.Key_Context1) {
                page.openOptions()
            } else if (k === Qt.Key_MediaPlay || k === Qt.Key_MediaPause || k === Qt.Key_MediaTogglePlayPause) {
                page.fm.toggle()
            } else if (k === Qt.Key_0 || k === Qt.Key_F2) {
                // al op dit scherm
            } else if (!Player.handleKey(event)) {
                event.accepted = false
            }
        }
        Keys.onReleased: {
            if (event.isAutoRepeat)
                return
            if (downKey !== 0 && event.key === downKey) {
                var k = downKey
                cancel()
                tapped(k)
                event.accepted = true
            }
        }
    }

    Column {
        id: content
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Retro.margin }
        spacing: Math.round(6 * Retro.unit)

        // Toestand
        Item {
            width: parent.width
            height: Retro.fontSmall * 1.4
            Text {
                id: stateText
                anchors.left: parent.left
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
                color: Retro.dim
                text: page.fm.missing ? Lang.t("Geen FM-radio gevonden", "No FM radio found")
                    : !page.fm.on ? Lang.t("Uit", "Off")
                    : page.fm.scanning || page.fm.searching ? Lang.t("Zoeken...", "Searching...")
                    : !page.fm.playing ? Lang.t("Even wachten...", "Please wait...")
                    : [page.fm.stereoText, page.fm.genre].filter(function(s) { return s !== "" }).join(" · ")
            }
            Text {
                anchors { left: stateText.right; leftMargin: Retro.margin; right: parent.right }
                horizontalAlignment: Text.AlignRight
                elide: Text.ElideRight
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall; bold: true }
                color: Retro.fg
                text: (page.fm.current ? page.fm.current.nr + "  " + (page.fm.current.name || page.fm.rdsName) : page.fm.rdsName)
                      + (Player.sleepMinutes > 0 ? "  z" : "")
            }
        }

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            color: page.fm.on ? Retro.fg : Retro.dim
            font { family: Retro.fontFamily; pixelSize: Math.round(76 * Retro.unit); bold: true }
            text: page.fm.format(page.fm.freq)
        }

        // Afstemschaal: streepje per MHz, blokjes voor opgeslagen zenders, dikke naald
        Item {
            id: dial
            width: parent.width
            height: Math.round(56 * Retro.unit)
            readonly property real pad: Math.round(14 * Retro.unit)
            function xFor(f) {
                return pad + (f - page.fm.minFreq) / (page.fm.maxFreq - page.fm.minFreq) * (width - 2 * pad)
            }
            Rectangle {
                anchors.fill: parent
                color: "transparent"
                border { color: Retro.dim; width: Retro.line }
            }
            Repeater {
                model: 21
                Item {
                    readonly property int mhz: 88 + index
                    readonly property bool big: mhz % 4 === 0
                    x: dial.xFor(mhz * 1000)
                    Rectangle {
                        x: -width / 2
                        y: Math.round(6 * Retro.unit)
                        width: Retro.line
                        height: Math.round((big ? 20 : 11) * Retro.unit)
                        color: Retro.dim
                    }
                    Text {
                        visible: big
                        x: Math.max(Retro.line * 2 - parent.x, Math.min(-width / 2, dial.width - parent.x - width - Retro.line * 2))
                        y: Math.round(28 * Retro.unit)
                        color: Retro.dim
                        font { family: Retro.fontFamily; pixelSize: Math.round(15 * Retro.unit) }
                        text: mhz
                    }
                }
            }
            Repeater {
                model: page.fm.stations
                Rectangle {
                    width: Math.round(6 * Retro.unit)
                    height: width
                    x: dial.xFor(modelData.freq) - width / 2
                    y: dial.height - height - Math.round(4 * Retro.unit)
                    color: Retro.fg
                }
            }
            Rectangle {
                x: dial.xFor(page.fm.freq) - width / 2
                width: Math.round(4 * Retro.unit)
                height: parent.height
                color: Retro.fg
            }
            MouseArea {
                anchors.fill: parent
                function tuneTo(x) {
                    var f = page.fm.minFreq + (x - dial.pad) / (dial.width - 2 * dial.pad) * (page.fm.maxFreq - page.fm.minFreq)
                    page.fm.tune(Math.max(page.fm.minFreq, Math.min(page.fm.maxFreq, f)))
                }
                onPressed: tuneTo(mouse.x)
                onPositionChanged: tuneTo(mouse.x)
            }
        }

        // Wat de zender meestuurt, zoals het nummer dat nu draait. Zonder tekst neemt dit geen
        // ruimte in; bij een andere zender wacht het inklappen even, anders verspringt alles.
        Item {
            id: textBox
            property int shownLines: 0
            readonly property int neededLines: radioText.text === "" ? 0 : radioText.lineCount
            function fit() {
                if (neededLines >= shownLines) {
                    shrinkTimer.stop()
                    shownLines = neededLines
                } else {
                    shrinkTimer.restart()
                }
            }
            onNeededLinesChanged: fit()
            Component.onCompleted: fit()
            Timer { id: shrinkTimer; interval: 12000; onTriggered: textBox.shownLines = textBox.neededLines }
            visible: shownLines > 0
            width: parent.width
            height: Math.round(Retro.fontSmall * 1.25 * shownLines)
            Text {
                id: radioText
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                color: Retro.fg
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
                text: page.fm.playing && radioAudio.routeFailed
                      ? Lang.t("Geen geluid? Probeer het met een koptelefoon", "No sound? Try it with headphones")
                      : page.fm.radioText
            }
        }

        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Retro.margin
            RetroButton { text: "|◀◀"; fontSize: Retro.font; onClicked: page.fm.seek(-1) }
            RetroButton { text: page.fm.on ? "■" : "▶"; onClicked: page.fm.toggle() }
            RetroButton { text: "▶▶|"; fontSize: Retro.font; onClicked: page.fm.seek(1) }
        }
    }

    // Opgeslagen zenders
    ListView {
        id: stationList
        anchors {
            left: parent.left; right: parent.right; top: content.bottom; bottom: hints.top
            leftMargin: Retro.margin; rightMargin: Retro.margin; topMargin: Retro.margin
        }
        clip: true
        model: page.fm.stations
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds
        highlightFollowsCurrentItem: false
        currentIndex: {
            for (var i = 0; i < page.fm.stations.length; ++i)
                if (page.fm.stations[i].freq === page.fm.freq)
                    return i
            return -1
        }
        onCurrentIndexChanged: scrollTimer.restart()
        onCountChanged: scrollTimer.restart()
        onHeightChanged: scrollTimer.restart()
        Timer {
            id: scrollTimer
            interval: 50
            onTriggered: if (stationList.currentIndex >= 0)
                             stationList.positionViewAtIndex(stationList.currentIndex, ListView.Contain)
        }

        delegate: Item {
            id: row
            width: stationList.width
            height: Math.round(Retro.rowHeight * 0.72)
            readonly property bool current: modelData.freq === page.fm.freq
            Rectangle {
                anchors.fill: parent
                color: Retro.fg
                visible: row.current
            }
            Text {
                id: nr
                anchors { left: parent.left; leftMargin: Retro.margin / 2; verticalCenter: parent.verticalCenter }
                width: Math.round(42 * Retro.unit)
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall; bold: row.current }
                color: row.current ? Retro.bg : Retro.dim
                text: modelData.nr
            }
            Text {
                anchors { left: nr.right; right: mhz.left; rightMargin: Retro.margin / 2; verticalCenter: parent.verticalCenter }
                elide: Text.ElideRight
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall; bold: row.current }
                color: row.current ? Retro.bg : Retro.fg
                text: page.fm.label(modelData)
            }
            Text {
                id: mhz
                anchors { right: parent.right; rightMargin: Retro.margin / 2; verticalCenter: parent.verticalCenter }
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
                color: row.current ? Retro.bg : Retro.dim
                text: page.fm.format(modelData.freq)
            }
            MouseArea {
                anchors.fill: parent
                onClicked: page.fm.recall(modelData.nr)
                onPressAndHold: page.openOptions(modelData)
            }
        }

        Text {
            anchors.centerIn: parent
            width: parent.width
            visible: stationList.count === 0
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            color: Retro.dim
            font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
            text: Lang.t("Nog geen zenders opgeslagen.\nDruk op # om te zoeken of op * om deze op te slaan.",
                         "No stations saved yet.\nPress # to search or * to save this one.")
        }
    }

    Column {
        id: hints
        visible: Retro.hints
        height: visible ? implicitHeight : 0
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Retro.margin }
        Repeater {
            model: [Lang.t("OK aan/uit · ◀▶ afstemmen, lang = zoeken", "OK on/off · ◀▶ tune, hold = seek"),
                    Lang.t("▲▼ of 1-9 zender · 1-9 lang = opslaan", "▲▼ or 1-9 station · hold 1-9 = save"),
                    Lang.t("* opslaan · # zoek alles · OK lang = opties", "* save · # find all · hold OK = options")]
            Text {
                width: hints.width
                height: Math.round(19 * Retro.unit)
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: Math.round(9 * Retro.unit)
                color: Retro.dim
                font { family: Retro.fontFamily; pixelSize: Math.round(15 * Retro.unit) }
                text: modelData
            }
        }
    }
}
