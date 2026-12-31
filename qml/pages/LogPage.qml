import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

// Logboek: waarom begon of stopte de muziek? Nieuwste bovenaan.
RetroPage {
    id: page
    pageTitle: Lang.t("Logboek", "Log")
    focusTarget: list

    function describe(code) {
        switch (code) {
        case "connected": return Lang.t("Verbonden met speaker", "Connected to speaker")
        case "connectfail": return Lang.t("Verbinden mislukt", "Connecting failed")
        case "leave": return Lang.t("Terug naar telefoon", "Back to the phone")
        case "lost": return Lang.t("Speaker kwijt", "Speaker lost")
        case "socket": return Lang.t("Verbinding valt weg", "Connection dropped")
        case "relaunch": return Lang.t("Speaker opnieuw gestart", "Speaker started again")
        case "slept": return Lang.t("Telefoon heeft geslapen", "Phone was asleep")
        case "back": return Lang.t("Verbinding terug", "Connection is back")
        case "speakerpause": return Lang.t("Speaker pauzeert zelf", "Speaker paused itself")
        case "buffering": return Lang.t("Speaker wacht op muziek", "Speaker waits for music")
        case "idle": return Lang.t("Speaker stopte het nummer", "Speaker stopped the song")
        case "resume": return Lang.t("Storing, speelt verder", "Hiccup, playing on")
        case "loadfail": return Lang.t("Nummer mislukt", "Song failed")
        case "syspause": return Lang.t("Systeem vraagt pauze", "System asks for pause")
        case "sysignored": return Lang.t("Pauze systeem genegeerd", "System pause ignored")
        case "phonepause": return Lang.t("Telefoon pauzeert muziek", "Phone paused the music")
        case "pause": return Lang.t("Pauze gekozen", "Pause chosen")
        case "sleep": return Lang.t("Slaaptimer", "Sleep timer")
        case "end": return Lang.t("Einde van de lijst", "End of the list")
        case "idlerelease": return Lang.t("Lang op pauze", "Paused for long")
        }
        return code
    }

    function build() {
        list.items = eventLog.entries().map(function(e) {
            return { title: page.describe(e.code), subtitle: e.time + (e.extra ? " · " + e.extra : "") }
        })
    }

    Component.onCompleted: build()
    Connections {
        target: eventLog
        onChanged: page.build()
    }

    RetroList {
        id: list
        anchors.fill: parent
        emptyText: Lang.t("Nog niets gebeurd", "Nothing happened yet")
    }
}
