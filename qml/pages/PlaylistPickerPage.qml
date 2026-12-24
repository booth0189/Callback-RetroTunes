import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

// Kies een playlist om nummers aan toe te voegen.
RetroPage {
    id: page
    pageTitle: Lang.t("Kies playlist", "Choose playlist")
    focusTarget: list

    property var paths: []

    function reload() {
        list.items = [{ kind: "new", title: Lang.t("+ Nieuwe playlist", "+ New playlist") }].concat(playlists.list())
    }

    Component.onCompleted: reload()

    RetroList {
        id: list
        anchors.fill: parent
        onActivated: {
            if (item.kind === "new") {
                pageStack.replace(Qt.resolvedUrl("TextInputPage.qml"), {
                    purpose: "newPlaylistAdd", paths: page.paths, pageTitle: Lang.t("Nieuwe playlist", "New playlist") })
                return
            }
            var n = playlists.addTracks(item.title, page.paths)
            Player.notify(n === 1 ? Lang.t("1 nummer toegevoegd aan ", "1 song added to ") + item.title
                                  : n + Lang.t(" nummers toegevoegd aan ", " songs added to ") + item.title)
            pageStack.pop()
        }
    }
}
