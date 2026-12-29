import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

// Eén scherm voor alle lijsten: artiesten, albums, nummers, genres,
// playlists, mappen, zoekresultaten en de wachtrij.
RetroPage {
    id: page
    focusTarget: gridMode ? grid : list

    readonly property bool albumMode: mode === "albums" || mode === "artistAlbums"
    readonly property bool gridMode: albumMode && Retro.albumGrid && list.count > 0

    property string mode: "songs"
    property string artist: ""
    property string album: ""
    property string genre: ""
    property string playlistName: ""
    property string smart: ""
    property string folder: ""
    property string query: ""

    readonly property bool isTrackList: mode === "songs" || mode === "albumTracks" || mode === "artistTracks"
                                        || mode === "genreTracks" || mode === "playlist" || mode === "smart"
                                        || mode === "search"

    // ------------------------------------------------------------ gegevens

    function loadItems() {
        switch (mode) {
        case "artists": return library.artists()
        case "artistAlbums":
            var albums = library.albums(artist)
            return [{ kind: "allTracks", title: Lang.t("Alle nummers", "All songs"), arrow: true }].concat(albums)
        case "albums": return library.albums("")
        case "genres": return library.genres()
        case "songs": return library.tracks("", "", "")
        case "albumTracks": return library.tracks(artist, album, "")
        case "artistTracks": return library.tracks(artist, "", "")
        case "genreTracks": return library.tracks("", "", genre)
        case "search": return library.search(query)
        case "playlist": return playlists.tracks(playlistName)
        case "smart":
            if (smart === "recent") return library.recentlyAdded(100)
            if (smart === "most") return library.mostPlayed(25)
            return library.recentlyPlayed(25)
        case "playlists":
            var out = [
                { kind: "newPlaylist", title: Lang.t("+ Nieuwe playlist", "+ New playlist") },
                { kind: "smart", smart: "recent", title: Lang.t("* Recent toegevoegd", "* Recently added") },
                { kind: "smart", smart: "most", title: Lang.t("* Meest afgespeeld", "* Most played") },
                { kind: "smart", smart: "played", title: Lang.t("* Recent afgespeeld", "* Recently played") }
            ]
            return out.concat(playlists.list())
        case "folders": return library.folderRoots()
        case "folder":
            var items = library.listFolder(folder)
            if (items.length > 0)
                items = [{ kind: "playFolder", title: Lang.t("▶ Speel deze map", "▶ Play this folder"), value: "" }].concat(items)
            return items
        case "queue": return queue.items()
        }
        return []
    }

    function reload() {
        var keep = list.currentIndex
        var items = loadItems()
        if (isTrackList && items.length > 0) {
            items = [{ kind: "playAll", title: Lang.t("▶ Alles afspelen", "▶ Play all"), value: "" },
                     { kind: "shuffleAll", title: "⇄ Shuffle", value: "" }].concat(items)
        }
        list.items = items
        if (mode === "queue" && keep <= 0)
            keep = queue.currentIndex
        list.currentIndex = Math.min(Math.max(0, keep), items.length - 1)
        if (mode === "queue" && keep === queue.currentIndex)
            list.positionViewAtIndex(list.currentIndex, ListView.Center)
    }

    function trackPaths() {
        var paths = []
        for (var i = 0; i < list.items.length; ++i)
            if (list.items[i].kind === "track")
                paths.push(list.items[i].path)
        return paths
    }

    function trackIndex(listIndex) {
        var n = 0
        for (var i = 0; i < listIndex; ++i)
            if (list.items[i].kind === "track")
                n++
        return n
    }

    // Alle nummers achter een item (artiest, album, map, ...)
    function pathsFor(item) {
        var src = []
        switch (item.kind) {
        case "track": return [item.path]
        case "artist": src = library.tracks(item.title, "", ""); break
        case "album": src = library.tracks(item.artist, item.title, ""); break
        case "genre": src = library.tracks("", "", item.title); break
        case "playlist": return playlists.paths(item.title)
        case "folder": return library.audioFilesIn(item.path)
        case "smart":
            src = item.smart === "recent" ? library.recentlyAdded(100)
                : (item.smart === "most" ? library.mostPlayed(25) : library.recentlyPlayed(25))
            break
        case "allTracks": src = library.tracks(artist, "", ""); break
        case "playAll":
        case "shuffleAll":
            return trackPaths()
        case "playFolder": return library.audioFilesIn(folder)
        }
        var paths = []
        for (var i = 0; i < src.length; ++i)
            paths.push(src[i].path)
        return paths
    }

    function push(props) {
        pageStack.push(Qt.resolvedUrl("BrowsePage.qml"), props)
    }

    function playAndShow(paths, index, shuffle) {
        if (paths.length === 0) {
            Player.notify(Lang.t("Geen nummers", "No songs"))
            return
        }
        Player.playPaths(paths, index, shuffle)
        pageStack.push(Qt.resolvedUrl("NowPlayingPage.qml"))
    }

    Component.onCompleted: reload()

    Connections {
        target: library
        onLibraryChanged: page.reload()
    }
    Connections {
        target: covers
        onCoversChanged: if (page.albumMode) page.reload()
    }
    Connections {
        target: playlists
        onChanged: if (page.mode === "playlist" || page.mode === "playlists") page.reload()
    }
    Connections {
        target: queue
        onQueueChanged: if (page.mode === "queue") page.reload()
        onCurrentChanged: if (page.mode === "queue") page.reload()
    }

    // ------------------------------------------------------------ lijst

    // Lijst of raster kiezen, boven de albums
    ViewSwitch {
        id: viewSwitch
        anchors { top: parent.top; left: parent.left; right: parent.right }
        visible: page.albumMode && list.count > 0
        onLeave: page.focusTarget.forceActiveFocus()
    }

    RetroGrid {
        id: grid
        anchors { top: viewSwitch.bottom; left: parent.left; right: parent.right; bottom: parent.bottom }
        upTarget: viewSwitch
        visible: page.gridMode
        items: page.gridMode ? list.items : []
        // De lijst onthoudt welk album gekozen is
        savedIndex: list.currentIndex
        onMoved: list.currentIndex = index
        onActivated: {
            list.currentIndex = index
            list.activated(index, item)
        }
        onOptionsRequested: {
            list.currentIndex = index
            list.optionsRequested(index, item)
        }
    }

    RetroList {
        id: list
        anchors {
            top: page.albumMode && count > 0 ? viewSwitch.bottom : parent.top
            left: parent.left; right: parent.right; bottom: parent.bottom
        }
        upTarget: page.albumMode && count > 0 ? viewSwitch : null
        // Zonder albums verdwijnt het balkje; de toetsen horen dan weer bij de lijst
        onCountChanged: if (count === 0 && page.albumMode && page.status === PageStatus.Active) forceActiveFocus()
        visible: !page.gridMode
        showCovers: page.albumMode && !page.gridMode
        emptyText: {
            if (library.scanning && page.mode !== "playlists") return Lang.t("Bibliotheek wordt gescand...", "Scanning library...")
            switch (page.mode) {
            case "playlist": return Lang.t("Deze playlist is leeg.\n\nHoud OK ingedrukt op een nummer, album of map en kies 'Voeg toe aan playlist'.", "This playlist is empty.\n\nHold OK on a song, album or folder and choose 'Add to playlist'.")
            case "search": return Lang.t("Niets gevonden", "Nothing found")
            case "queue": return Lang.t("De wachtrij is leeg", "The queue is empty")
            case "smart": return Lang.t("Nog niets afgespeeld", "Nothing played yet")
            case "folder": return Lang.t("Geen muziek in deze map", "No music in this folder")
            }
            return Lang.t("Geen muziek gevonden.\n\nZet muziek in de map Muziek of voeg een map toe bij Instellingen > Muziekmappen.", "No music found.\n\nPut music in the Music folder or add a folder in Settings > Music folders.")
        }

        onActivated: {
            switch (item.kind) {
            case "artist":
                page.push({ mode: "artistAlbums", artist: item.title, pageTitle: item.title })
                break
            case "allTracks":
                page.push({ mode: "artistTracks", artist: page.artist, pageTitle: page.artist })
                break
            case "album":
                page.push({ mode: "albumTracks", artist: item.artist, album: item.title, pageTitle: item.title })
                break
            case "genre":
                page.push({ mode: "genreTracks", genre: item.title, pageTitle: item.title })
                break
            case "playlist":
                page.push({ mode: "playlist", playlistName: item.title, pageTitle: item.title })
                break
            case "smart":
                page.push({ mode: "smart", smart: item.smart, pageTitle: item.title.substring(2) })
                break
            case "newPlaylist":
                pageStack.push(Qt.resolvedUrl("TextInputPage.qml"), { purpose: "newPlaylist", pageTitle: Lang.t("Nieuwe playlist", "New playlist") })
                break
            case "folder":
                page.push({ mode: "folder", folder: item.path, pageTitle: item.title })
                break
            case "playFolder":
                page.playAndShow(page.pathsFor(item), 0, false)
                break
            case "playAll":
                page.playAndShow(page.trackPaths(), 0, false)
                break
            case "shuffleAll":
                page.playAndShow(page.trackPaths(), -1, true)
                break
            case "track":
                if (page.mode === "queue") {
                    queue.jumpTo(index)
                    Player.pendingSeek = 0
                    Player.startOutput(true)
                    pageStack.pop()
                } else {
                    page.playAndShow(page.trackPaths(), page.trackIndex(index), false)
                }
                break
            }
        }

        onOptionsRequested: {
            if (item.kind === "newPlaylist")
                return
            pageStack.push(Qt.resolvedUrl("ActionsPage.qml"), {
                item: item,
                itemIndex: page.mode === "queue" ? index : page.trackIndex(index),
                context: page.mode,
                playlistName: page.playlistName,
                paths: page.pathsFor(item),
                pageTitle: item.title
            })
        }
    }
}
