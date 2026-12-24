import QtQuick 2.6
import Amber.Mpris 1.0

// Wat RetroTunes nu speelt, via dezelfde koppeling als het vergrendelscherm
Item {
    // Volledige naam op de bus, bv. org.mpris.MediaPlayer2.retrotunes.instance30
    readonly property string service: {
        var s = mpris.availableServices
        for (var i = 0; i < s.length; ++i)
            if (s[i].indexOf("retrotunes") >= 0)
                return s[i]
        return ""
    }
    readonly property bool playing: service !== "" && mpris.currentService === service
                                    && mpris.playbackStatus === Mpris.Playing
    readonly property string title: text(mpris.metaData.title)
    readonly property string artist: text(mpris.metaData.contributingArtist)
    readonly property string cover: text(mpris.metaData.artUrl)

    function text(v) {
        if (v === undefined || v === null)
            return ""
        return typeof v !== "string" && v.join ? v.join(", ") : String(v)
    }

    MprisController {
        id: mpris
        singleService: true
    }
    onServiceChanged: if (service !== "") mpris.currentService = service
    Component.onCompleted: if (service !== "") mpris.currentService = service
}
