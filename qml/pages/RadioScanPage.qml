import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

// Zoekt de hele FM-band af en toont wat er te ontvangen is.
//   OK = luisteren, OK lang of Menu = opslaan
RetroPage {
    id: page
    focusTarget: list

    readonly property var fm: Player.fm
    pageTitle: fm.scanning || fm.scanPending ? Lang.t("Zoeken... ", "Searching... ") + fm.found.length
                                             : Lang.t("Gevonden: ", "Found: ") + fm.found.length

    function build() {
        var a = []
        for (var i = 0; i < fm.found.length; ++i) {
            var f = fm.found[i]
            var s = fm.stationAt(f)
            var name = s && s.name ? s.name : (fm.foundNames[f] || "")
            a.push({ id: "station", freq: f, title: (f === fm.freq && !fm.scanning ? "♪ " : "") + fm.format(f) + (name ? " " + name : ""),
                     value: s ? Lang.t("nr ", "no. ") + s.nr : "" })
        }
        if (!fm.scanning && !fm.scanPending) {
            if (a.length > 0)
                a.push({ id: "all", title: Lang.t("Alles opslaan", "Save all") })
            a.push({ id: "again", title: Lang.t("Opnieuw zoeken", "Search again") })
        }
        var keep = list.currentIndex
        list.items = a
        list.currentIndex = Math.min(Math.max(0, keep), Math.max(0, a.length - 1))
    }

    Component.onCompleted: {
        fm.scan()
        build()
    }
    // Weg van dit scherm: niet op de achtergrond blijven zoeken
    Component.onDestruction: {
        fm.scanPending = false
        fm.endScan()
    }

    Connections {
        target: page.fm
        onFoundChanged: page.build()
        onScanningChanged: page.build()
        onScanPendingChanged: page.build()
        onFoundNamesChanged: page.build()
        onStationsChanged: page.build()
        onFreqChanged: page.build()
    }

    RetroList {
        id: list
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: footer.top }
        emptyText: page.fm.scanning || page.fm.scanPending ? Lang.t("Even geduld, dit kan een minuut duren", "Please wait, this can take a minute") : ""
        onActivated: {
            if (item.id === "all")
                page.fm.saveAllFound()
            else if (item.id === "again")
                page.fm.scan()
            else {
                page.fm.tune(item.freq)
                page.fm.start()
            }
        }
        onOptionsRequested: if (item.id === "station") page.fm.save(item.freq, 0)
    }

    Item {
        id: footer
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: visible ? Retro.rowHeight * 0.7 : 0
        visible: Retro.hints
        Text {
            anchors.centerIn: parent
            font { family: Retro.fontFamily; pixelSize: Math.round(15 * Retro.unit) }
            color: Retro.dim
            text: Lang.t("OK = luisteren · OK lang = opslaan", "OK = listen · hold OK = save")
        }
    }
}
