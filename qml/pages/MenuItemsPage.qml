import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

// Kies welke onderdelen in het hoofdmenu staan. Instellingen blijft altijd staan.
RetroPage {
    id: page
    pageTitle: Lang.t("Hoofdmenu", "Main menu")
    focusTarget: list

    function build() {
        var keep = list.currentIndex
        var m = []
        for (var i = 0; i < Retro.menuActions.length; ++i) {
            var a = Retro.menuActions[i]
            m.push({ action: a, title: Retro.menuTitle(a),
                     value: Retro.menuVisible(a) ? Lang.t("aan", "on") : Lang.t("uit", "off") })
        }
        m.push({ action: "settings", title: Retro.menuTitle("settings"), value: Lang.t("altijd", "always") })
        list.items = m
        list.currentIndex = Math.min(Math.max(0, keep), m.length - 1)
    }

    Component.onCompleted: build()

    RetroList {
        id: list
        anchors.fill: parent
        onActivated: {
            if (item.action === "settings") {
                Player.notify(Lang.t("Instellingen blijft altijd staan", "Settings always stays"))
                return
            }
            Retro.toggleMenu(item.action)
            page.build()
        }
    }
}
