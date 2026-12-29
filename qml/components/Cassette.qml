import QtQuick 2.0
import "cassette.js" as Tape

// Cassette die afspeelt: draaiende spoelen, band loopt van links naar rechts
// met de voortgang mee, albumhoes als sticker en titel/artiest op het etiket
// (lichtkrant als de tekst te lang is).
Canvas {
    id: cassette

    property string title: ""
    property string artist: ""
    property url coverUrl: ""       // bv. image://cover/n/<sleutel>, in hoge resolutie
    property real progress: 0       // 0..1
    property bool playing: false
    property color bg: "black"
    property color fg: "white"
    property color dim: "gray"
    property string edge: ""        // kleur van de omlijning, leeg = donker

    property real angleL: 0
    property real angleR: 0
    property real scroll: 0
    property string _loadedCover: ""

    implicitWidth: 380
    implicitHeight: 236
    // Niet Canvas.FramebufferObject: dan crasht Qt zodra het scherm uit en weer
    // aan gaat (telefoon dicht- en openklappen) terwijl het bandje draait.
    renderTarget: Canvas.Image
    renderStrategy: Canvas.Cooperative

    onTitleChanged: { scroll = 0; requestPaint() }
    onArtistChanged: requestPaint()
    onProgressChanged: if (!ticker.running) requestPaint()
    onBgChanged: requestPaint()
    onFgChanged: requestPaint()
    onEdgeChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onAvailableChanged: if (available) loadCover()
    onCoverUrlChanged: loadCover()
    onImageLoaded: requestPaint()

    function loadCover() {
        var url = String(coverUrl)
        if (url === _loadedCover)
            return
        if (_loadedCover !== "")
            unloadImage(_loadedCover)
        _loadedCover = url
        if (url !== "")
            loadImage(url)
        requestPaint()
    }

    Timer {
        id: ticker
        interval: 40
        repeat: true
        running: cassette.playing && cassette.visible && Qt.application.active
        onTriggered: {
            var dt = interval / 1000
            var k = 30 * Math.PI   // bandsnelheid: kleine spoel draait sneller
            cassette.angleL -= dt * k / Tape.cassetteReelRadius(cassette.progress, true)
            cassette.angleR -= dt * k / Tape.cassetteReelRadius(cassette.progress, false)
            cassette.scroll += dt
            cassette.requestPaint()
        }
    }

    onPaint: {
        var ctx = getContext("2d")
        var cover = (_loadedCover !== "" && isImageLoaded(_loadedCover)) ? _loadedCover : null
        Tape.cassetteDraw(ctx, width, height, {
            bg: String(bg), fg: String(fg), dim: String(dim), edge: edge,
            title: title, artist: artist, progress: progress,
            angleL: angleL, angleR: angleR, scroll: scroll, cover: cover
        })
    }
}
