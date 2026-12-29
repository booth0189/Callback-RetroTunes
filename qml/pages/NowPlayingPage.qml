import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

// Nu speelt.
//   OK / 5        : afspelen / pauze   (OK lang = opties)
//   links/rechts  : vorige / volgende  (ook 4 / 6)
//   omhoog/omlaag : 10 s vooruit / terug (ook 3 / 1)
//   Op een Nest: omhoog/omlaag = volume van de speaker, 1 / 3 blijven spoelen
//   9 = apparaat kiezen (deze telefoon of een speaker)
//   * shuffle, # herhalen, Menu = opties, Terug = terug
RetroPage {
    id: page
    pageTitle: Lang.t("Nu speelt", "Now playing")
    focusTarget: keyCatcher

    readonly property bool isNowPlaying: true
    readonly property var info: Player.currentInfo
    readonly property real dur: Player.duration
    readonly property real pos: Player.position

    // Alle nummers van het album dat nu speelt (lijst onder het bandje)
    readonly property var albumTracks: info.album ? library.tracks(info.albumArtist || "", info.album, "") : []
    function albumPaths() {
        var p = []
        for (var i = 0; i < albumTracks.length; ++i)
            p.push(albumTracks[i].path)
        return p
    }

    // Hoogte die overblijft voor de cassette of hoes, zodat de knoppen nooit
    // over de toetsuitleg onderin vallen (ook niet op een lager scherm).
    readonly property real mediaRoom: Math.max(60 * Retro.unit,
        hints.y - 2 * Retro.margin - 5 * content.spacing
        - statusRow.height - albumText.height - progress.height - times.height - buttons.height
        - (Retro.cassette ? 0 : titleText.height + artistText.height + 2 * content.spacing))

    function chooseDevice() {
        pageStack.push(Qt.resolvedUrl("SpeakerPage.qml"))
    }

    function castVolume(step) {
        cast.changeVolume(step)
        Player.notify("Volume: " + cast.volume + "%")
    }

    function openOptions() {
        if (!Player.hasTrack)
            return
        pageStack.push(Qt.resolvedUrl("ActionsPage.qml"), {
            item: info, context: "nowplaying", paths: [queue.currentPath], pageTitle: info.title || Lang.t("Opties", "Options") })
    }

    Item {
        id: keyCatcher
        anchors.fill: parent
        focus: true

        property bool okDown: false
        Timer {
            id: longPress
            interval: 600
            onTriggered: { keyCatcher.okDown = false; page.openOptions() }
        }

        Keys.onPressed: {
            var k = event.key
            event.accepted = true
            if (k === Qt.Key_Return || k === Qt.Key_Enter || k === Qt.Key_Select) {
                if (!event.isAutoRepeat) { okDown = true; longPress.restart() }
            } else if (k === Qt.Key_Left) {
                Player.previous()
            } else if (k === Qt.Key_Right) {
                Player.next()
            } else if (k === Qt.Key_Up || k === Qt.Key_2) {
                if (Player.casting) page.castVolume(5); else Player.seekBy(10000)
            } else if (k === Qt.Key_Down || k === Qt.Key_8) {
                if (Player.casting) page.castVolume(-5); else Player.seekBy(-10000)
            } else if (k === Qt.Key_Escape || k === Qt.Key_Backspace) {
                // Qt.Key_Back handelt Sailfish zelf af, zie RetroList.qml
                if (!event.isAutoRepeat)
                    pageStack.pop()
            } else if (k === Qt.Key_Menu || k === Qt.Key_F1 || k === Qt.Key_Context1) {
                page.openOptions()
            } else if (k === Qt.Key_9) {
                if (!event.isAutoRepeat)
                    page.chooseDevice()
            } else if (k === Qt.Key_0 || k === Qt.Key_F2) {
                // al op dit scherm
            } else if (!Player.handleKey(event)) {
                event.accepted = false
            }
        }
        Keys.onReleased: {
            var k = event.key
            if ((k === Qt.Key_Return || k === Qt.Key_Enter || k === Qt.Key_Select) && !event.isAutoRepeat) {
                if (okDown && longPress.running) {
                    longPress.stop()
                    okDown = false
                    Player.toggle()
                }
                event.accepted = true
            }
        }
    }

    Column {
        id: content
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Retro.margin }
        spacing: Math.round(8 * Retro.unit)

        // Positie in de wachtrij + shuffle/herhalen
        Item {
            id: statusRow
            width: parent.width
            height: Math.round(Retro.fontSmall * 1.6)
            // Waar het nummer speelt; toets 9 of erop tikken = ander apparaat
            Rectangle {
                id: device
                // In het midden; opgeschoven als de teller of de tekens rechts anders in de weg staan
                readonly property real from: queueText.width > 0 ? queueText.width + Retro.margin : 0
                readonly property real to: statusRow.width - (modeText.width > 0 ? modeText.width + Retro.margin : 0)
                readonly property real side: Retro.margin * 0.75
                width: Math.min(to - from, deviceText.implicitWidth + deviceArrow.width + 2.5 * side)
                x: Math.round(Math.max(from, Math.min(to - width, (statusRow.width - width) / 2)))
                height: parent.height
                color: deviceTap.pressed || Player.casting ? Retro.fg : "transparent"
                border { color: Retro.fg; width: 1 }
                Text {
                    id: deviceText
                    anchors { left: parent.left; leftMargin: device.side; right: deviceArrow.left; rightMargin: device.side / 2; verticalCenter: parent.verticalCenter }
                    elide: Text.ElideRight
                    font { family: Retro.fontFamily; pixelSize: Retro.fontSmall; bold: true }
                    color: deviceTap.pressed || Player.casting ? Retro.bg : Retro.fg
                    text: cast.connecting ? Lang.t("Verbinden...", "Connecting...")
                                          : Lang.t("Speelt op: ", "Playing on: ") + Player.outputName()
                }
                Text {
                    id: deviceArrow
                    anchors { right: parent.right; rightMargin: device.side; verticalCenter: parent.verticalCenter }
                    font: deviceText.font
                    color: deviceText.color
                    text: "▾"
                }
                MouseArea {
                    id: deviceTap
                    anchors { fill: parent; margins: -Retro.margin }
                    onClicked: page.chooseDevice()
                }
            }
            Text {
                id: queueText
                anchors.left: parent.left
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
                color: Retro.dim
                text: queue.count > 0 ? (queue.currentIndex + 1) + "/" + queue.count : ""
            }
            Text {
                id: modeText
                anchors.right: parent.right
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall; bold: true }
                color: Retro.fg
                text: (queue.shuffle ? "⇄ " : "")
                      + (queue.repeatMode === 1 ? "↻" : (queue.repeatMode === 2 ? "↻1" : ""))
                      + (Player.sleepMinutes > 0 ? "  z" : "")
            }
        }

        // Cassette (standaard) ...
        Cassette {
            id: tape
            visible: Retro.cassette
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.round(Math.min(parent.width, page.mediaRoom * 380 / 236))
            height: visible ? Math.floor(width * 236 / 380) : 0
            title: page.info.title || ""
            artist: page.info.artist || ""
            coverUrl: page.info.coverKey ? "image://cover/n/" + page.info.coverKey : ""
            progress: page.dur > 0 ? Math.min(1, page.pos / page.dur) : 0
            playing: Player.isPlaying
            bg: Retro.bg
            fg: Retro.fg
            dim: Retro.dim
            edge: Retro.pal.tapeEdge || ""
            MouseArea {
                anchors.fill: parent
                // tikken wisselt tussen cassette en hoes
                onClicked: Retro.cassetteSetting.value = !Retro.cassette
                onPressAndHold: page.openOptions()
            }
        }

        // ... of de albumhoes
        Rectangle {
            id: coverFrame
            visible: !Retro.cassette
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(parent.width * 0.62, page.height * 0.33, page.mediaRoom)
            height: visible ? width : 0
            color: Retro.bg
            border { color: Retro.fg; width: Retro.line }

            Text {
                anchors.centerIn: parent
                visible: coverImg.status !== Image.Ready
                text: "♪"
                color: Retro.dim
                font { family: Retro.fontFamily; pixelSize: coverFrame.width * 0.5 }
            }
            Image {
                id: coverImg
                anchors { fill: parent; margins: Retro.line * 2 }
                asynchronous: true
                fillMode: Image.PreserveAspectFit
                sourceSize { width: width; height: height }
                smooth: !Retro.retroCovers
                source: Retro.coverSource(page.info.coverKey)
            }
            MouseArea {
                anchors.fill: parent
                // tikken wisselt tussen cassette en hoes
                onClicked: Retro.cassetteSetting.value = !Retro.cassette
                onPressAndHold: page.openOptions()
            }
        }

        // Titel / artiest / album
        Text {
            id: titleText
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            color: Retro.fg
            font { family: Retro.fontFamily; pixelSize: Retro.fontLarge; bold: true }
            text: page.info.title || Lang.t("Niets geselecteerd", "Nothing selected")
            visible: !Retro.cassette
        }
        Text {
            id: artistText
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            color: Retro.fg
            font { family: Retro.fontFamily; pixelSize: Retro.font }
            visible: !Retro.cassette
            text: page.info.artist || ""
        }
        Text {
            id: albumText
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            color: Retro.dim
            font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
            text: (page.info.album || "") + (Retro.cassette && page.info.year > 0 ? " \u00B7 " + page.info.year : "")
        }

        // Voortgangsbalk van blokjes
        Item {
            id: progress
            width: parent.width
            height: Math.round(22 * Retro.unit)
            readonly property int blocks: 24
            readonly property real fraction: page.dur > 0 ? Math.min(1, page.pos / page.dur) : 0
            Row {
                anchors.fill: parent
                spacing: Math.max(1, Math.round(2 * Retro.unit))
                Repeater {
                    model: progress.blocks
                    Rectangle {
                        width: (progress.width - (progress.blocks - 1) * parent.spacing) / progress.blocks
                        height: progress.height
                        color: (index + 0.5) / progress.blocks <= progress.fraction ? Retro.fg : "transparent"
                        border { color: Retro.dim; width: 1 }
                    }
                }
            }
            MouseArea {
                anchors.fill: parent
                anchors.margins: -Retro.margin
                onClicked: if (page.dur > 0) Player.seekTo(page.dur * Math.max(0, Math.min(1, (mouse.x - Retro.margin) / progress.width)))
            }
        }
        Item {
            id: times
            width: parent.width
            height: Retro.fontSmall * 1.3
            Text {
                anchors.left: parent.left
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
                color: Retro.fg
                text: library.formatTime(page.pos)
            }
            Text {
                anchors.right: parent.right
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
                color: Retro.fg
                text: page.dur > 0 ? "-" + library.formatTime(Math.max(0, page.dur - page.pos)) : ""
            }
        }

        // Knoppen voor aanraakbediening
        Row {
            id: buttons
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Retro.margin
            RetroButton { text: "|◀◀"; fontSize: Retro.font; onClicked: Player.previous() }
            RetroButton { text: Player.isPlaying ? "II" : "▶"; onClicked: Player.toggle() }
            RetroButton { text: "▶▶|"; fontSize: Retro.font; onClicked: Player.next() }
        }
    }

    // Nummers van het album
    ListView {
        id: trackList
        anchors {
            left: parent.left; right: parent.right; top: content.bottom; bottom: hints.top
            leftMargin: Retro.margin; rightMargin: Retro.margin; topMargin: Retro.margin
        }
        clip: true
        visible: count > 1 && height > Retro.rowHeight * 0.8
        model: page.albumTracks
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds
        currentIndex: {
            for (var i = 0; i < page.albumTracks.length; ++i)
                if (page.albumTracks[i].path === queue.currentPath)
                    return i
            return -1
        }
        // Na het opbouwen van de lijst naar het nummer dat speelt scrollen
        onCurrentIndexChanged: scrollTimer.restart()
        onCountChanged: scrollTimer.restart()
        onHeightChanged: scrollTimer.restart()
        Component.onCompleted: scrollTimer.restart()
        Timer {
            id: scrollTimer
            interval: 50
            onTriggered: if (trackList.currentIndex >= 0)
                             trackList.positionViewAtIndex(trackList.currentIndex, ListView.Center)
        }
        highlightFollowsCurrentItem: false

        delegate: Item {
            id: trackRow
            width: trackList.width
            height: Math.round(Retro.rowHeight * 0.72)
            readonly property bool current: modelData.path === queue.currentPath
            Rectangle {
                anchors.fill: parent
                color: Retro.fg
                visible: trackRow.current
            }
            Text {
                id: nr
                anchors { left: parent.left; leftMargin: Retro.margin / 2; verticalCenter: parent.verticalCenter }
                width: Math.round(42 * Retro.unit)
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall; bold: trackRow.current }
                color: trackRow.current ? Retro.bg : Retro.dim
                text: trackRow.current ? (Player.isPlaying ? "▶" : "II")
                                       : (modelData.track > 0 ? (modelData.track < 10 ? "0" : "") + modelData.track : "·")
            }
            Text {
                anchors {
                    left: nr.right; right: len.left; rightMargin: Retro.margin / 2
                    verticalCenter: parent.verticalCenter
                }
                elide: Text.ElideRight
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall; bold: trackRow.current }
                color: trackRow.current ? Retro.bg : Retro.fg
                text: modelData.title
            }
            Text {
                id: len
                anchors { right: parent.right; rightMargin: Retro.margin / 2; verticalCenter: parent.verticalCenter }
                font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
                color: trackRow.current ? Retro.bg : Retro.dim
                text: modelData.durationText || ""
            }
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    if (trackRow.current)
                        Player.toggle()
                    else
                        Player.playPaths(page.albumPaths(), index, false)
                }
            }
        }
    }

    // Toetsuitleg: elke regel wordt zo nodig kleiner in plaats van af te breken
    Column {
        id: hints
        visible: Retro.hints
        height: visible ? implicitHeight : 0
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Retro.margin }
        Repeater {
            model: [Player.casting ? Lang.t("OK pauze · ◀▶ vorige/volgende · ▲▼ volume", "OK pause · ◀▶ previous/next · ▲▼ volume")
                                   : Lang.t("OK pauze · ◀▶ vorige/volgende · ▲▼ spoelen", "OK pause · ◀▶ previous/next · ▲▼ seek"),
                    Lang.t("9 apparaat · * shuffle · # herhalen · OK lang = opties", "9 device · * shuffle · # repeat · hold OK = options")]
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
