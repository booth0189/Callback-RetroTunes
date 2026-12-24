import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

RetroPage {
    id: page
    pageTitle: "RetroTunes"
    focusTarget: menu

    function buildMenu() {
        var m = []
        for (var i = 0; i < Retro.menuActions.length; ++i) {
            var a = Retro.menuActions[i]
            if (!Retro.menuVisible(a) || (a === "now" && !Player.hasTrack))
                continue
            var entry = { action: a, title: Retro.menuTitle(a) }
            if (a === "shuffle")
                entry.value = "⇄"
            else
                entry.arrow = true
            if (a === "now") {
                var info = Player.currentInfo
                entry.subtitle = (info.title || "") + (info.artist ? " - " + info.artist : "")
            }
            m.push(entry)
        }
        m.push({ action: "settings", title: Retro.menuTitle("settings"), arrow: true })
        var keep = menu.currentIndex
        menu.items = m
        menu.currentIndex = Math.min(Math.max(0, keep), m.length - 1)
    }

    function browse(mode, title) {
        pageStack.push(Qt.resolvedUrl("BrowsePage.qml"), { mode: mode, pageTitle: title })
    }

    Component.onCompleted: buildMenu()

    Connections {
        target: queue
        onCurrentChanged: page.buildMenu()
        onQueueChanged: page.buildMenu()
    }
    Connections {
        target: Retro
        onHiddenMenuChanged: page.buildMenu()
    }
    Connections {
        target: Lang
        onEnglishChanged: page.buildMenu()
    }

    RetroList {
        id: menu
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: footer.top }
        allowBack: false

        onActivated: {
            switch (item.action) {
            case "now": Player.requestNowPlaying(); break
            case "playlists":
            case "artists":
            case "albums":
            case "songs":
            case "genres":
            case "folders":
                page.browse(item.action, item.title)
                break
            case "search":
                pageStack.push(Qt.resolvedUrl("TextInputPage.qml"), { purpose: "search", pageTitle: Lang.t("Zoeken", "Search") })
                break
            case "shuffle":
                if (Player.shuffleAll())
                    Player.requestNowPlaying()
                break
            case "settings":
                pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
                break
            }
        }
    }

    Item {
        id: footer
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: Retro.rowHeight * 0.7
        Rectangle {
            anchors { left: parent.left; right: parent.right; top: parent.top }
            height: 1
            color: Retro.dim
        }
        Text {
            anchors.centerIn: parent
            font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
            color: Retro.dim
            text: library.scanning
                  ? Lang.t("Bibliotheek bijwerken... ", "Updating library... ") + library.scanProgress
                  : library.trackCount + Lang.t(" nummers", " songs")
        }
    }
}
