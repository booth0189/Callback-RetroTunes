pragma Singleton
import QtQuick 2.0
import QtMultimedia 5.0
import "../i18n"

// Centrale speler. Gebruikt 'queue' en 'library' uit C++.
QtObject {
    id: player

    readonly property bool isPlaying: media.playbackState === MediaPlayer.PlayingState
    readonly property bool hasTrack: queue.count > 0 && queue.currentPath !== ""
    readonly property real position: media.position
    readonly property real duration: media.duration > 0 ? media.duration : currentInfo.duration || 0
    readonly property var currentInfo: queue.currentPath !== "" ? infoFor(queue.currentPath, library.english) : ({})

    // Tussen twee nummers staat de speler heel even stil. Voor het vergrendel- en
    // buitenscherm telt dat als doorspelen, anders knippert daar het gewone scherm.
    property bool changing: false
    readonly property bool playingSteady: isPlaying || changing
    property Timer changeTimer: Timer {
        interval: 2500
        onTriggered: player.changing = false
    }
    function beginChange() {
        changing = true
        changeTimer.restart()
    }

    // Pas na de EndOfMedia-melding verder: play() tijdens die melding wordt soms weer gestopt
    property Timer advanceTimer: Timer {
        interval: 0
        onTriggered: player.trackEnded()
    }

    property real pendingSeek: queue.savedPosition

    // Hoes als los bestand, voor het vergrendelscherm en het buitenscherm
    property string artUrl: ""
    readonly property string artPath: isPlaying || artUrl !== "" ? queue.currentPath : ""
    onArtPathChanged: if (artPath !== "") artTimer.restart()
    property Timer artTimer: Timer {
        interval: 30
        onTriggered: player.artUrl = library.exportCover(queue.currentPath)
    }
    property string countedPath: ""
    property int errorStreak: 0

    // Slaaptimer (minuten, 0 = uit)
    property int sleepMinutes: 0
    property real sleepEndsAt: 0

    // Korte meldingen onderin het scherm
    property string toastText: ""
    property bool toastVisible: false

    // De taal hoort erbij, zodat "Onbekende artiest" meewisselt
    function infoFor(path, english) {
        return library.trackInfo(path)
    }

    signal nowPlayingRequested()

    property MediaPlayer media: MediaPlayer {
        source: queue.currentUrl
        autoLoad: true

        onStatusChanged: {
            if (status === MediaPlayer.EndOfMedia) {
                player.beginChange()
                player.advanceTimer.restart()
            } else if (status === MediaPlayer.Loaded || status === MediaPlayer.Buffered)
                player.errorStreak = 0
        }
        onPlaybackStateChanged: {
            if (playbackState === MediaPlayer.PlayingState && player.pendingSeek > 0) {
                seek(player.pendingSeek)
                player.pendingSeek = 0
            }
            if (playbackState !== MediaPlayer.PlayingState)
                queue.savePosition(position)
        }
        onPositionChanged: {
            if (duration > 0 && position > duration / 2 && player.countedPath !== queue.currentPath) {
                player.countedPath = queue.currentPath
                library.markPlayed(queue.currentPath)
            }
        }
        onError: {
            player.notify(Lang.t("Kan niet afspelen: ", "Cannot play: ") + (player.currentInfo.title || Lang.t("onbekend", "unknown")))
            player.errorStreak += 1
            if (player.errorStreak < queue.count)
                skipTimer.restart()
        }
    }

    property Timer skipTimer: Timer {
        interval: 800
        onTriggered: {
            if (queue.next(true)) {
                player.beginChange()
                player.media.play()
            }
        }
    }

    property Timer saveTimer: Timer {
        interval: 5000
        repeat: true
        running: player.isPlaying
        onTriggered: queue.savePosition(player.media.position)
    }

    property Timer sleepTimer: Timer {
        interval: 1000
        repeat: true
        running: player.sleepMinutes > 0
        onTriggered: {
            if (Date.now() >= player.sleepEndsAt) {
                player.pause()
                player.sleepMinutes = 0
                player.notify(Lang.t("Slaaptimer: gepauzeerd", "Sleep timer: paused"))
            }
        }
    }

    property Timer toastTimer: Timer {
        interval: 2200
        onTriggered: player.toastVisible = false
    }

    function notify(text) {
        toastText = text
        toastVisible = true
        toastTimer.restart()
    }

    // --------------------------------------------------------------- bediening

    function playPaths(paths, index, shuffle) {
        if (!paths || paths.length === 0)
            return
        pendingSeek = 0
        queue.play(paths, index === undefined ? 0 : index, shuffle === true)
        media.play()
    }

    function shuffleAll() {
        var all = library.tracks("", "", "")
        var paths = []
        for (var i = 0; i < all.length; ++i)
            paths.push(all[i].path)
        if (paths.length === 0) {
            notify(Lang.t("Geen muziek gevonden", "No music found"))
            return false
        }
        playPaths(paths, -1, true)
        return true
    }

    function play() {
        if (!hasTrack) {
            shuffleAll()
            return
        }
        media.play()
    }

    function pause() {
        changing = false
        media.pause()
    }

    function toggle() {
        if (isPlaying)
            pause()
        else
            play()
    }

    function next() {
        var wasPlaying = playingSteady
        pendingSeek = 0
        if (queue.next(false)) {
            if (wasPlaying) {
                beginChange()
                media.play()
            }
        } else {
            notify(Lang.t("Einde van de lijst", "End of the list"))
        }
    }

    function previous() {
        var wasPlaying = playingSteady
        pendingSeek = 0
        if (media.position > 3000) {
            media.seek(0)
            return
        }
        if (queue.previous()) {
            if (wasPlaying) {
                beginChange()
                media.play()
            }
        } else {
            media.seek(0)
        }
    }

    function seekBy(ms) {
        if (!hasTrack)
            return
        var target = Math.max(0, media.position + ms)
        if (duration > 0)
            target = Math.min(target, duration - 500)
        media.seek(target)
    }

    function seekTo(ms) {
        if (hasTrack)
            media.seek(Math.max(0, ms))
    }

    function trackEnded() {
        if (queue.repeatMode === 2) {
            media.seek(0)
            media.play()
            return
        }
        if (queue.next(true)) {
            media.play()
        } else {
            // Einde van de wachtrij: terug naar het eerste nummer, gestopt
            changing = false
            queue.jumpTo(0)
            media.stop()
        }
    }

    function toggleShuffle() {
        queue.shuffle = !queue.shuffle
        notify(queue.shuffle ? Lang.t("Shuffle: aan", "Shuffle: on") : Lang.t("Shuffle: uit", "Shuffle: off"))
    }

    function cycleRepeat() {
        queue.cycleRepeat()
        notify(Lang.t("Herhalen: ", "Repeat: ") + repeatText())
    }

    function repeatText() {
        return queue.repeatMode === 1 ? Lang.t("alles", "all") : (queue.repeatMode === 2 ? Lang.t("één nummer", "one song") : Lang.t("uit", "off"))
    }

    function cycleSleep() {
        var steps = [0, 15, 30, 60, 90]
        var i = steps.indexOf(sleepMinutes)
        sleepMinutes = steps[(i + 1) % steps.length]
        sleepEndsAt = Date.now() + sleepMinutes * 60000
        notify(sleepMinutes > 0 ? Lang.t("Slaaptimer: ", "Sleep timer: ") + sleepMinutes + " min" : Lang.t("Slaaptimer: uit", "Sleep timer: off"))
    }

    function sleepText() {
        if (sleepMinutes <= 0)
            return Lang.t("uit", "off")
        var left = Math.max(0, Math.ceil((sleepEndsAt - Date.now()) / 60000))
        return left + " min"
    }

    function requestNowPlaying() {
        if (hasTrack)
            nowPlayingRequested()
        else
            notify(Lang.t("Er speelt nog niets", "Nothing is playing yet"))
    }

    // Sneltoetsen die overal werken. Geeft true terug als de toets is afgehandeld.
    function handleKey(event) {
        switch (event.key) {
        case Qt.Key_5:
        case Qt.Key_MediaPlay:
        case Qt.Key_MediaPause:
        case Qt.Key_MediaTogglePlayPause:
            toggle()
            return true
        case Qt.Key_4:
        case Qt.Key_MediaPrevious:
            previous()
            return true
        case Qt.Key_6:
        case Qt.Key_MediaNext:
            next()
            return true
        case Qt.Key_1:
            seekBy(-10000)
            return true
        case Qt.Key_3:
            seekBy(10000)
            return true
        case Qt.Key_Asterisk:
            toggleShuffle()
            return true
        case Qt.Key_NumberSign:
            cycleRepeat()
            return true
        case Qt.Key_0:
        case Qt.Key_F2:
            requestNowPlaying()
            return true
        case Qt.Key_MediaStop:
            pause()
            return true
        }
        return false
    }
}
