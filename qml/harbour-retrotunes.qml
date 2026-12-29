import QtQuick 2.0
import Sailfish.Silica 1.0
import "pages"
import "components"
import "i18n"

ApplicationWindow {
    id: app

    initialPage: Component { MainPage { } }
    cover: Qt.resolvedUrl("cover/CoverPage.qml")
    allowedOrientations: Orientation.Portrait

    function openNowPlaying() {
        var top = pageStack.currentPage
        if (top && top.isNowPlaying === true)
            return
        pageStack.push(Qt.resolvedUrl("pages/NowPlayingPage.qml"))
    }

    function openRadio() {
        var open = pageStack.find(function(p) { return p.isRadio === true })
        if (open === pageStack.currentPage && open)
            return
        if (open)
            pageStack.pop(open)
        else
            pageStack.push(Qt.resolvedUrl("pages/RadioPage.qml"))
    }

    FmRadio { }

    // Teksten die uit C++ komen in dezelfde taal
    Binding {
        target: library
        property: "english"
        value: Lang.english
    }

    Connections {
        target: Player
        onNowPlayingRequested: app.openNowPlaying()
        onRadioRequested: app.openRadio()
    }

    // Systeemkoppeling (vergrendelscherm, koptelefoonknoppen). Optioneel.
    Loader {
        source: Qt.resolvedUrl("components/MprisBridge.qml")
    }

    // Muziek op een Nest: de telefoon levert het nummer, dus die moet wakker blijven
    Loader {
        source: Qt.resolvedUrl("components/CastAwake.qml")
    }

    // Buitenscherm van de 8020: hoes en nummer tonen tijdens het afspelen
    OuterControl { }

    Component.onDestruction: queue.savePosition(Player.position)
}
