import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

// Optiemenu voor een nummer, album, artiest, map, playlist of het huidige nummer.
RetroPage {
    id: page
    focusTarget: list

    property var item: ({})
    property int itemIndex: -1
    property string context: ""        // modus van de vorige lijst, of "nowplaying"
    property string playlistName: ""
    property var paths: []
    property bool confirmDelete: false

    function build() {
        var a = []
        if (confirmDelete) {
            a.push({ id: "cancel", title: Lang.t("Nee, annuleren", "No, cancel") })
            a.push({ id: "deleteYes", title: Lang.t("Ja, verwijderen", "Yes, delete") })
        } else if (context === "musicfolder") {
            a.push({ id: "cancel", title: Lang.t("Nee, annuleren", "No, cancel") })
            a.push({ id: "removeFolder", title: Lang.t("Verwijder uit RetroTunes", "Remove from RetroTunes"),
                     subtitle: Lang.t("De bestanden blijven staan", "The files are not deleted") })
        } else if (context === "resetfolders") {
            a.push({ id: "cancel", title: Lang.t("Nee, annuleren", "No, cancel") })
            a.push({ id: "resetFolders", title: Lang.t("Ja, herstellen", "Yes, restore"),
                     subtitle: Lang.t("Je eigen mappenlijst vervalt", "Your own folder list is dropped") })
        } else if (context === "nowplaying") {
            a.push({ id: "speaker", title: Lang.t("Speel af op", "Play on"), subtitle: Player.outputName(), arrow: true })
            a.push({ id: "addToPlaylist", title: Lang.t("Voeg toe aan playlist", "Add to playlist"), arrow: true })
            a.push({ id: "goAlbum", title: Lang.t("Ga naar album", "Go to album"), arrow: true })
            a.push({ id: "goArtist", title: Lang.t("Ga naar artiest", "Go to artist"), arrow: true })
            a.push({ id: "viewQueue", title: Lang.t("Wachtrij bekijken", "View queue"), arrow: true })
            a.push({ id: "shuffle", title: "Shuffle", value: queue.shuffle ? Lang.t("aan", "on") : Lang.t("uit", "off") })
            a.push({ id: "repeat", title: Lang.t("Herhalen", "Repeat"), value: Player.repeatText() })
            a.push({ id: "sleep", title: Lang.t("Slaaptimer", "Sleep timer"), value: Player.sleepText() })
        } else {
            if (paths.length > 0) {
                a.push({ id: "playNow", title: Lang.t("Nu afspelen", "Play now") })
                if (paths.length > 1)
                    a.push({ id: "shufflePlay", title: Lang.t("Shuffle afspelen", "Shuffle play") })
                if (context !== "queue") {
                    a.push({ id: "playNext", title: Lang.t("Speel hierna", "Play next") })
                    a.push({ id: "append", title: Lang.t("Zet in wachtrij", "Add to queue") })
                }
                a.push({ id: "addToPlaylist", title: Lang.t("Voeg toe aan playlist", "Add to playlist"), arrow: true })
            }
            if (item.kind === "track" && context !== "queue") {
                a.push({ id: "goAlbum", title: Lang.t("Ga naar album", "Go to album"), arrow: true })
                a.push({ id: "goArtist", title: Lang.t("Ga naar artiest", "Go to artist"), arrow: true })
            }
            if (context === "playlist" && item.kind === "track") {
                a.push({ id: "moveUp", title: Lang.t("Omhoog verplaatsen", "Move up") })
                a.push({ id: "moveDown", title: Lang.t("Omlaag verplaatsen", "Move down") })
                a.push({ id: "removeFromPlaylist", title: Lang.t("Verwijder uit playlist", "Remove from playlist") })
            }
            if (context === "queue") {
                a.push({ id: "removeFromQueue", title: Lang.t("Verwijder uit wachtrij", "Remove from queue") })
                a.push({ id: "clearQueue", title: Lang.t("Wachtrij wissen", "Clear queue") })
            }
            if (context === "albums" || context === "artistAlbums")
                a.push({ id: "albumView", title: Retro.albumGrid ? Lang.t("Toon albums als lijst", "Show albums as list")
                                                                 : Lang.t("Toon albums als raster", "Show albums as grid") })
            if (item.kind === "album" && paths.length > 0) {
                if (covers.fetched(item.artist, item.title))
                    a.push({ id: "removeCover", title: Lang.t("Opgehaalde hoes weg", "Remove found cover") })
                else if (!covers.busy && covers.canSearch(paths[0]))
                    a.push({ id: "findCover", title: Lang.t("Zoek hoes op internet", "Find cover online"),
                             subtitle: Lang.t("Vraagt musicbrainz.org naar dit album", "Asks musicbrainz.org about this album") })
            }
            if (item.kind === "playlist") {
                a.push({ id: "rename", title: Lang.t("Naam wijzigen", "Rename") })
                a.push({ id: "deletePlaylist", title: Lang.t("Playlist verwijderen", "Delete playlist") })
            }
        }
        var keep = list.currentIndex
        list.items = a
        list.currentIndex = Math.min(Math.max(0, keep), a.length - 1)
    }

    function showNowPlaying() {
        pageStack.replace(Qt.resolvedUrl("NowPlayingPage.qml"))
    }

    function count(n) {
        return n === 1 ? Lang.t("1 nummer", "1 song") : n + Lang.t(" nummers", " songs")
    }

    function run(id) {
        switch (id) {
        case "playNow":
            Player.playPaths(paths, 0, false)
            showNowPlaying()
            break
        case "shufflePlay":
            Player.playPaths(paths, -1, true)
            showNowPlaying()
            break
        case "playNext":
            queue.playNext(paths)
            Player.notify(Lang.t("Speelt hierna: ", "Playing next: ") + count(paths.length))
            pageStack.pop()
            break
        case "append":
            queue.append(paths)
            Player.notify(Lang.t("In wachtrij: ", "Queued: ") + count(paths.length))
            pageStack.pop()
            break
        case "speaker":
            pageStack.replace(Qt.resolvedUrl("SpeakerPage.qml"))
            break
        case "albumView":
            Retro.albumGridSetting.value = !Retro.albumGrid
            pageStack.pop()
            break
        case "findCover":
            covers.searchAlbum(paths[0])
            Player.notify(Lang.t("Hoes zoeken...", "Looking for a cover..."), 4000)
            pageStack.pop()
            break
        case "removeCover":
            covers.remove(item.artist, item.title)
            pageStack.pop()
            break
        case "addToPlaylist":
            pageStack.replace(Qt.resolvedUrl("PlaylistPickerPage.qml"), { paths: paths })
            break
        case "goAlbum":
            pageStack.replace(Qt.resolvedUrl("BrowsePage.qml"), {
                mode: "albumTracks", artist: item.albumArtist, album: item.album, pageTitle: item.album })
            break
        case "goArtist":
            pageStack.replace(Qt.resolvedUrl("BrowsePage.qml"), {
                mode: "artistAlbums", artist: item.albumArtist, pageTitle: item.albumArtist })
            break
        case "viewQueue":
            pageStack.replace(Qt.resolvedUrl("BrowsePage.qml"), { mode: "queue", pageTitle: Lang.t("Wachtrij", "Queue") })
            break
        case "shuffle":
            Player.toggleShuffle()
            build()
            break
        case "repeat":
            Player.cycleRepeat()
            build()
            break
        case "sleep":
            Player.cycleSleep()
            build()
            break
        case "moveUp":
            playlists.move(playlistName, itemIndex, itemIndex - 1)
            pageStack.pop()
            break
        case "moveDown":
            playlists.move(playlistName, itemIndex, itemIndex + 1)
            pageStack.pop()
            break
        case "removeFromPlaylist":
            playlists.removeAt(playlistName, itemIndex)
            Player.notify(Lang.t("Verwijderd uit playlist", "Removed from playlist"))
            pageStack.pop()
            break
        case "removeFromQueue":
            var wasCurrent = itemIndex === queue.currentIndex
            var wasPlaying = Player.isPlaying
            queue.removeAt(itemIndex)
            if (wasCurrent && wasPlaying && queue.count > 0)
                Player.startOutput(true)
            pageStack.pop()
            break
        case "clearQueue":
            Player.stopOutput()
            queue.clear()
            pageStack.pop()
            break
        case "rename":
            pageStack.replace(Qt.resolvedUrl("TextInputPage.qml"), {
                purpose: "rename", oldName: item.title, initialText: item.title, pageTitle: Lang.t("Naam wijzigen", "Rename") })
            break
        case "deletePlaylist":
            confirmDelete = true
            pageTitle = Lang.t("Verwijderen?", "Delete?")
            list.currentIndex = 0
            build()
            break
        case "deleteYes":
            playlists.remove(item.title)
            Player.notify(Lang.t("Playlist verwijderd", "Playlist deleted"))
            pageStack.pop()
            break
        case "resetFolders":
            library.resetMusicFolders()
            Player.notify(Lang.t("Standaardmappen hersteld", "Default folders restored"))
            pageStack.pop()
            break
        case "removeFolder":
            library.removeMusicFolder(item.path)
            Player.notify(Lang.t("Verwijderd: ", "Removed: ") + item.title)
            pageStack.pop()
            break
        case "cancel":
            pageStack.pop()
            break
        }
    }

    Component.onCompleted: build()

    RetroList {
        id: list
        anchors.fill: parent
        onActivated: page.run(item.id)
    }
}
