import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

RetroPage {
    id: page
    pageTitle: Lang.t("Instellingen", "Settings")
    focusTarget: list

    function folderSummary() {
        var names = library.musicFolders().map(function(f) { return f.title })
        return names.length > 0 ? names.join(", ") : Lang.t("Geen mappen", "No folders")
    }

    function build() {
        var keep = list.currentIndex
        list.items = [
            { id: "language", title: "Taal / Language", value: Lang.english ? "English" : "Nederlands" },
            { id: "menu", title: Lang.t("Hoofdmenu", "Main menu"),
              subtitle: Lang.t("Kies wat je ziet", "Choose what you see") + " · " + Retro.menuVisibleCount() + "/" + Retro.menuActions.length,
              value: ">" },
            { id: "folder", title: Lang.t("Muziekmappen", "Music folders"),
              subtitle: folderSummary(), value: ">" },
            { id: "theme", title: Lang.t("Kleuren", "Colours"), subtitle: Retro.themeName, value: ">" },
            { id: "style", title: Lang.t("Nu speelt", "Now playing"), value: Retro.cassette ? "cassette" : Lang.t("hoes", "cover") },
            { id: "albums", title: "Albums", value: Retro.albumGrid ? Lang.t("raster", "grid") : Lang.t("lijst", "list") },
            { id: "outer", title: Lang.t("Buitenscherm", "Outer display"),
              subtitle: Lang.t("Hoes en nummer tijdens afspelen", "Cover and song while playing"),
              value: Retro.outer ? Lang.t("aan", "on") : Lang.t("uit", "off") },
            { id: "covers", title: Lang.t("Retro hoesjes", "Retro covers"), value: Retro.retroCovers ? Lang.t("aan", "on") : Lang.t("uit", "off") },
            { id: "findcovers", title: Lang.t("Hoezen zoeken", "Find covers"),
              subtitle: covers.waiting ? Lang.t("MusicBrainz is druk, even wachten...", "MusicBrainz is busy, waiting...")
                          : covers.busy ? Lang.t("OK = stoppen · gevonden: ", "OK = stop · found: ") + covers.found
                                    : Lang.t("Vraagt musicbrainz.org naar je albums", "Asks musicbrainz.org about your albums"),
              value: covers.busy ? covers.done + "/" + covers.total : "" },
            { id: "scanlines", title: "Scanlines", value: Retro.scanlines ? Lang.t("aan", "on") : Lang.t("uit", "off") },
            { id: "hints", title: Lang.t("Toetshulp", "Key hints"), value: Retro.hints ? Lang.t("aan", "on") : Lang.t("uit", "off") },
            { id: "speaker", title: Lang.t("Speel af op", "Play on"), subtitle: Player.outputName(), value: ">" },
            { id: "sleep", title: Lang.t("Slaaptimer", "Sleep timer"), value: Player.sleepText() },
            { id: "rescan", title: Lang.t("Bibliotheek opnieuw scannen", "Rescan library"),
              subtitle: library.scanning ? Lang.t("Bezig... ", "Busy... ") + library.scanProgress : library.trackCount + Lang.t(" nummers", " songs") },
            { id: "log", title: Lang.t("Logboek", "Log"), subtitle: Lang.t("Waarom stopte de muziek?", "Why did the music stop?"), value: ">" },
            { id: "about", title: Lang.t("Over RetroTunes", "About RetroTunes"), subtitle: Lang.t("Versie ", "Version ") + appVersion + Lang.t(" · voor Commodore Callback 8020", " · for Commodore Callback 8020") }
        ]
        list.currentIndex = Math.min(Math.max(0, keep), list.items.length - 1)
    }

    // Voor de melding na het scannen
    property bool scanAsked: false
    property int countBefore: 0

    Component.onCompleted: build()

    Connections {
        target: Lang
        onEnglishChanged: page.build()
    }
    Connections {
        target: covers
        onProgressChanged: page.build()
    }
    Connections {
        target: cast
        onStateChanged: page.build()
    }
    Connections {
        target: Retro
        onHiddenMenuChanged: page.build()
    }
    Connections {
        target: library
        onScanningChanged: {
            page.build()
            if (!library.scanning && page.scanAsked) {
                page.scanAsked = false
                var diff = library.trackCount - page.countBefore
                Player.notify(Lang.t("Klaar: ", "Done: ") + library.trackCount + Lang.t(" nummers", " songs")
                              + (diff > 0 ? " (" + diff + Lang.t(" nieuw)", " new)") : (diff < 0 ? " (" + (-diff) + Lang.t(" weg)", " removed)") : Lang.t(", niets veranderd", ", nothing changed"))))
            }
        }
        onLibraryChanged: page.build()
        onRootsChanged: page.build()
    }

    RetroList {
        id: list
        anchors.fill: parent
        onActivated: {
            switch (item.id) {
            case "folder":
                pageStack.push(Qt.resolvedUrl("MusicFoldersPage.qml"))
                return
            case "language": Lang.next(); break
            case "speaker":
                pageStack.push(Qt.resolvedUrl("SpeakerPage.qml"))
                return
            case "log":
                pageStack.push(Qt.resolvedUrl("LogPage.qml"))
                return
            case "menu":
                pageStack.push(Qt.resolvedUrl("MenuItemsPage.qml"))
                return
            case "theme": Retro.nextTheme(); break
            case "style": Retro.cassetteSetting.value = !Retro.cassette; break
            case "albums": Retro.albumGridSetting.value = !Retro.albumGrid; break
            case "outer": Retro.outerSetting.value = !Retro.outer; break
            case "covers": Retro.retroCoversSetting.value = !Retro.retroCovers; break
            case "findcovers":
                if (covers.busy) {
                    covers.stop()
                } else if (library.scanning) {
                    Player.notify(Lang.t("Bibliotheek wordt gescand...", "Scanning library..."))
                } else {
                    covers.searchMissing()
                }
                break
            case "scanlines": Retro.scanlinesSetting.value = !Retro.scanlines; break
            case "hints": Retro.hintsSetting.value = !Retro.hints; break
            case "sleep": Player.cycleSleep(); break
            case "rescan":
                page.countBefore = library.trackCount
                page.scanAsked = true
                library.rescan()
                Player.notify(Lang.t("Bibliotheek wordt gescand...", "Scanning library..."))
                break
            case "about":
                Player.notify(Lang.t("RetroTunes speelt MP3, FLAC, M4A/AAC, Ogg, Opus en WAV. Playlists staan in Muziek/Playlists.", "RetroTunes plays MP3, FLAC, M4A/AAC, Ogg, Opus and WAV. Playlists are stored in Music/Playlists."))
                break
            }
            page.build()
        }
    }
}
