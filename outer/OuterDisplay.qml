import QtQuick 2.6

// Buitenscherm van de Commodore Callback 8020 (128 x 160).
// Het startscherm van Sailfish (lipstick) laadt dit bestand via de dconf-sleutel
// /desktop/lipstick-jolla-home/aux_display_view en vult lit, ringing,
// callerNumber en callerName in.
// Speelt RetroTunes: albumhoes, titel, artiest en klok. Anders (en bij een
// inkomend gesprek) is gewoon het oorspronkelijke buitenscherm te zien.
// Alles wat kan ontbreken zit in een Loader, zodat dit bestand altijd laadt.
Rectangle {
    id: face

    property bool lit
    property bool ringing
    property string callerNumber
    property string callerName

    readonly property string stockFace: "/usr/share/feature-commodore/auxdisplay/AuxDisplay.qml"
    readonly property var player: playerLoader.item
    // Bij een nieuw nummer meldt de speler soms heel even "gestopt"; dan blijft de hoes staan
    readonly property bool playing: player !== null && player.playing
    property bool holding: false
    readonly property bool showMusic: !ringing && player !== null && player.service !== "" && (playing || holding)
    onPlayingChanged: {
        if (playing) {
            holdTimer.stop()
            holding = true
        } else {
            holdTimer.restart()
        }
    }
    Timer { id: holdTimer; interval: 1500; onTriggered: face.holding = false }

    width: 128
    height: 160
    color: "black"

    Loader { id: playerLoader; source: "PlayerSource.qml" }
    Loader { id: previousLoader; source: "PreviousFace.qml" }

    // ---- het oorspronkelijke scherm
    Loader {
        id: base
        property bool triedStock: false
        readonly property string wanted: {
            var p = previousLoader.item ? previousLoader.item.path : ""
            return p !== "" && p.indexOf("/harbour-retrotunes/") < 0 ? p : face.stockFace
        }
        anchors.fill: parent
        visible: !face.showMusic
        source: "file://" + (triedStock ? face.stockFace : wanted)
        // Bestaat het vorige scherm niet meer, dan het standaardscherm
        onStatusChanged: if (status === Loader.Error && !triedStock && wanted !== face.stockFace) triedStock = true
    }
    Binding { target: base.item; when: base.item !== null && base.item.lit !== undefined; property: "lit"; value: face.lit && !face.showMusic }
    Binding { target: base.item; when: base.item !== null && base.item.ringing !== undefined; property: "ringing"; value: face.ringing }
    Binding { target: base.item; when: base.item !== null && base.item.callerNumber !== undefined; property: "callerNumber"; value: face.callerNumber }
    Binding { target: base.item; when: base.item !== null && base.item.callerName !== undefined; property: "callerName"; value: face.callerName }

    // Noodscherm als er geen ander scherm te laden is
    Text {
        anchors.centerIn: parent
        width: parent.width - 8
        visible: !face.showMusic && base.status === Loader.Error
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: "white"
        font { pixelSize: face.ringing ? 18 : 40; bold: true }
        text: face.ringing ? (face.callerName || face.callerNumber || "☎") : clock.text
    }

    // ---- muziek
    Item {
        anchors.fill: parent
        visible: face.showMusic

        Text {
            id: clock
            anchors { right: parent.right; rightMargin: 4 }
            y: 1
            color: "white"
            font { pixelSize: 13; bold: true }
            text: Qt.formatTime(new Date(), "HH:mm")
            Timer {
                interval: 5000
                repeat: true
                running: face.lit
                triggeredOnStart: true
                onTriggered: clock.text = Qt.formatTime(new Date(), "HH:mm")
            }
        }
        Text {
            x: 4
            y: 1
            color: "#a5a0ff"
            font { pixelSize: 13; bold: true }
            text: "♪"
        }

        Text {
            anchors.centerIn: cover
            visible: !cover.hasCover
            color: "#a5a0ff"
            font.pixelSize: 64
            text: "♫"
        }
        // Twee afbeeldingen: de oude hoes blijft staan tot de nieuwe geladen is
        Item {
            id: cover
            x: 11
            y: 18
            width: 106
            height: 106

            readonly property string wanted: face.player ? face.player.cover : ""
            property Image front: imageA
            readonly property bool hasCover: wanted !== "" && front.status === Image.Ready

            function load() {
                if (wanted === "" || String(front.source) === wanted)
                    return
                var back = front === imageA ? imageB : imageA
                back.source = wanted
                swap(back)
            }
            function swap(image) {
                if (image !== front && image.status === Image.Ready && String(image.source) === wanted)
                    front = image
            }
            onWantedChanged: load()
            Component.onCompleted: load()

            Image {
                id: imageA
                anchors.fill: parent
                visible: cover.hasCover && cover.front === imageA
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                sourceSize { width: 212; height: 212 }
                onStatusChanged: cover.swap(imageA)
            }
            Image {
                id: imageB
                anchors.fill: parent
                visible: cover.hasCover && cover.front === imageB
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                sourceSize { width: 212; height: 212 }
                onStatusChanged: cover.swap(imageB)
            }
        }

        ScrollText {
            x: 4
            y: 125
            width: 120
            active: face.lit && face.showMusic
            color: "white"
            pixelSize: 14
            bold: true
            text: face.player ? face.player.title : ""
        }
        ScrollText {
            x: 4
            y: 143
            width: 120
            active: face.lit && face.showMusic
            color: "#c8c8c8"
            pixelSize: 12
            text: face.player ? face.player.artist : ""
        }
    }
}
