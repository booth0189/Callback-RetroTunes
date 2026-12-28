import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

// Opties van de FM-radio, voor de zender die nu aan staat of een zender uit de lijst.
RetroPage {
    id: page
    focusTarget: list

    property var station: null
    readonly property var fm: Player.fm
    readonly property var saved: station ? fm.stationNr(station.nr) : fm.current
    pageTitle: saved ? fm.label(saved) : fm.frequencyText

    function build() {
        var a = []
        if (saved) {
            a.push({ id: "rename", title: Lang.t("Naam wijzigen", "Rename"), arrow: true })
            a.push({ id: "remove", title: Lang.t("Zender verwijderen", "Remove station") })
        } else if (!station) {
            a.push({ id: "save", title: Lang.t("Zender opslaan", "Save station") })
        }
        if (!station) {
            a.push({ id: "scan", title: Lang.t("Alle zenders zoeken", "Find all stations"), arrow: true })
            if (fm.on && radioAudio.speakerAllowed)
                a.push({ id: "speaker", title: Lang.t("Luidspreker", "Loudspeaker"),
                         value: radioAudio.speaker ? Lang.t("aan", "on") : Lang.t("uit", "off") })
            a.push({ id: "sleep", title: Lang.t("Slaaptimer", "Sleep timer"), value: Player.sleepText() })
        }
        var keep = list.currentIndex
        list.items = a
        list.currentIndex = Math.min(Math.max(0, keep), a.length - 1)
    }

    function run(id) {
        switch (id) {
        case "save":
            fm.save(fm.freq, 0)
            pageStack.pop()
            break
        case "rename":
            pageStack.replace(Qt.resolvedUrl("TextInputPage.qml"), {
                purpose: "station", stationNr: saved.nr, initialText: saved.name || fm.rdsName,
                pageTitle: Lang.t("Naam wijzigen", "Rename") })
            break
        case "remove":
            fm.remove(saved.nr)
            pageStack.pop()
            break
        case "scan":
            pageStack.replace(Qt.resolvedUrl("RadioScanPage.qml"))
            break
        case "speaker":
            radioAudio.setSpeaker(!radioAudio.speaker)
            break
        case "sleep":
            Player.cycleSleep()
            build()
            break
        }
    }

    Component.onCompleted: build()

    Connections {
        target: radioAudio
        onSpeakerChanged: page.build()
    }

    RetroList {
        id: list
        anchors.fill: parent
        onActivated: page.run(item.id)
    }
}
