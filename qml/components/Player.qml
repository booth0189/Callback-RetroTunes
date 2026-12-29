pragma Singleton
import QtQuick 2.0
import QtMultimedia 5.0
import "../i18n"

// Centrale speler. Gebruikt 'queue' en 'library' uit C++.
QtObject {
    id: player

    // Speelt de muziek op een Nest (of andere Cast-speaker), dan staat 'media' stil
    // en gaat alles via 'cast' uit C++.
    readonly property bool casting: cast.connected
    readonly property bool castHere: casting && cast.path !== "" && cast.path === queue.currentPath
    readonly property bool isPlaying: casting ? cast.playing : media.playbackState === MediaPlayer.PlayingState
    readonly property bool hasTrack: queue.count > 0 && queue.currentPath !== ""
    readonly property real position: castHere ? cast.position
                                     : casting || (pendingSeek > 0 && !isPlaying) ? pendingSeek : media.position
    readonly property real duration: media.duration > 0 ? media.duration : currentInfo.duration || 0
    readonly property var currentInfo: queue.currentPath !== "" ? infoFor(queue.currentPath, library.english, covers.revision) : ({})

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

    // FM-radio (FmRadio.qml). radioMode: de radio is het laatst gebruikt, dus de
    // algemene knoppen (5, 4/6, koptelefoon, buitenscherm) horen bij de radio.
    property var fm: null
    property bool radioMode: false
    readonly property bool radioOn: fm !== null && fm.on
    function leaveRadio() {
        radioMode = false
        if (radioOn)
            fm.stop()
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
    property Connections coverEvents: Connections {
        target: covers
        onCoversChanged: if (player.artPath !== "") player.artTimer.restart()
        onFinished: {
            var ok = found === 1 ? Lang.t("1 hoes gevonden", "1 cover found") : found + Lang.t(" hoezen gevonden", " covers found")
            if (error === "network")
                player.notify((found > 0 ? ok + ". " : "") + Lang.t("Zoeken gestopt: geen verbinding met internet", "Search stopped: no internet connection"), 5000)
            else if (error === "busy")
                player.notify((found > 0 ? ok + ". " : "") + Lang.t("MusicBrainz is nu te druk. Probeer het later nog eens.", "MusicBrainz is too busy now. Try again later."), 6000)
            else if (error === "" && searched === 0)
                player.notify(Lang.t("Er missen geen hoezen", "No covers are missing"), 4000)
            else if (error === "" && searched === 1 && found === 0)
                player.notify(Lang.t("Geen hoes gevonden", "No cover found"), 4000)
            else
                player.notify(ok + (searched > 1 ? Lang.t(" van ", " of ") + searched : ""), 4000)
        }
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
    signal radioRequested()

    property MediaPlayer media: MediaPlayer {
        source: queue.currentUrl
        autoLoad: true

        onStatusChanged: {
            if (status === MediaPlayer.EndOfMedia) {
                player.beginChange()
                player.advanceTimer.restart()
            } else if (!player.casting && (status === MediaPlayer.Loaded || status === MediaPlayer.Buffered))
                player.errorStreak = 0
        }
        onPlaybackStateChanged: {
            if (playbackState === MediaPlayer.PlayingState)
                player.leaveRadio()
            if (playbackState === MediaPlayer.PlayingState && player.pendingSeek > 0) {
                seek(player.pendingSeek)
                player.pendingSeek = 0
            }
            if (playbackState === MediaPlayer.PausedState && !player.ownPause && !player.casting)
                eventLog.add("phonepause")
            player.ownPause = false
            if (playbackState !== MediaPlayer.PlayingState && !player.casting)
                queue.savePosition(position)
        }
        onPositionChanged: player.countPlayed()
        onError: {
            // De speaker speelt het misschien wel; die meldt het zelf als het niet lukt
            if (player.casting)
                return
            player.notify(Lang.t("Kan niet afspelen: ", "Cannot play: ") + (player.currentInfo.title || Lang.t("onbekend", "unknown")))
            player.errorStreak += 1
            if (player.errorStreak < queue.count)
                skipTimer.restart()
        }
    }

    function countPlayed() {
        if (isPlaying && duration > 0 && position > duration / 2 && countedPath !== queue.currentPath) {
            countedPath = queue.currentPath
            library.markPlayed(queue.currentPath)
        }
    }

    // ------------------------------------------------- Nest of andere speaker

    property bool resumeOnCast: false

    // id "" = deze telefoon
    function playOn(id) {
        if (id === "") {
            if (!casting && !cast.connecting)
                return
            var resume = casting && isPlaying
            if (casting)
                pendingSeek = Math.max(1, position)
            cast.leave()
            if (resume)
                media.play()
            notify(Lang.t("Speelt op de telefoon", "Playing on the phone"))
            return
        }
        if (id === cast.deviceId)
            return
        // Van speaker naar speaker: daar verder waar het was
        resumeOnCast = isPlaying
        if (casting)
            pendingSeek = Math.max(1, position)
        cast.connectTo(id)
    }

    // Laat het huidige nummer horen op de telefoon of de speaker.
    // fresh: vanaf het begin (of pendingSeek) in plaats van verder na pauze
    function startOutput(fresh) {
        if (!casting) {
            media.play()
            return
        }
        leaveRadio()
        if (fresh || !castHere) {
            var from = pendingSeek
            pendingSeek = 0
            cast.load(queue.currentPath, currentInfo, library.exportCover(queue.currentPath), from)
        } else {
            cast.play()
        }
    }

    function stopOutput() {
        changing = false
        media.stop()
        if (casting)
            cast.stopMedia()
    }

    property Connections castEvents: Connections {
        target: cast
        onReady: {
            var was = player.media.playbackState === MediaPlayer.PlayingState
            if (was || player.media.playbackState === MediaPlayer.PausedState && player.pendingSeek === 0)
                player.pendingSeek = player.media.position
            player.media.pause()
            player.errorStreak = 0
            player.notify(Lang.t("Speelt op ", "Playing on ") + cast.deviceName)
            if ((was || player.resumeOnCast) && player.hasTrack && !player.radioMode)
                player.startOutput(true)
            player.resumeOnCast = false
        }
        onConnectFailed: {
            player.resumeOnCast = false
            player.notify(Lang.t("Verbinden met de speaker lukt niet", "Cannot connect to the speaker"))
        }
        onLost: {
            // Niet ineens hard op de telefoon verder: wachten tot er op play wordt gedrukt
            player.changing = false
            player.pendingSeek = Math.max(1, positionMs)
            queue.savePosition(positionMs)
            player.notify(Lang.t("Speaker gestopt. Je bent terug op de telefoon", "Speaker stopped. You are back on the phone"))
        }
        onFinished: {
            player.errorStreak = 0
            player.beginChange()
            player.advanceTimer.restart()
        }
        onStarted: player.errorStreak = 0
        onLoadFailed: {
            player.errorStreak += 1
            var why = format !== "" ? Lang.t("dit is ", "this is ") + format + Lang.t(", dat kent de speaker niet", ", which the speaker does not know")
                    : reached ? Lang.t("de speaker kan dit bestand niet aan", "the speaker cannot handle this file")
                              : Lang.t("de speaker kan je telefoon niet bereiken", "the speaker cannot reach your phone")
            player.notify((player.currentInfo.title || "") + ": " + why, 6000)
            if (player.errorStreak < Math.min(3, queue.count)) {
                player.skipTimer.restart()
            } else {
                player.errorStreak = 0
                player.changing = false
            }
        }
        onPositionChanged: if (player.castHere) player.countPlayed()
        onPlayingChanged: if (!cast.playing && player.castHere) queue.savePosition(cast.position)
    }

    // Lang op pauze: speaker loslaten, anders blijft de telefoon er wakker voor
    property Timer castIdleTimer: Timer {
        interval: 600000
        running: player.casting && !player.playingSteady
        onTriggered: {
            eventLog.add("idlerelease")
            player.playOn("")
        }
    }

    property Timer skipTimer: Timer {
        interval: 800
        onTriggered: {
            if (queue.next(true)) {
                player.beginChange()
                player.startOutput(true)
            }
        }
    }

    property Timer saveTimer: Timer {
        interval: 5000
        repeat: true
        running: player.isPlaying
        onTriggered: queue.savePosition(player.position)
    }

    property Timer sleepTimer: Timer {
        interval: 1000
        repeat: true
        running: player.sleepMinutes > 0
        onTriggered: {
            if (Date.now() >= player.sleepEndsAt) {
                var radio = player.radioOn
                if (radio)
                    player.fm.stop()
                eventLog.add("sleep")
                player.pause()
                player.sleepMinutes = 0
                player.notify(radio ? Lang.t("Slaaptimer: radio uit", "Sleep timer: radio off")
                                    : Lang.t("Slaaptimer: gepauzeerd", "Sleep timer: paused"))
            }
        }
    }

    property Timer toastTimer: Timer {
        interval: 2200
        onTriggered: player.toastVisible = false
    }

    function notify(text, ms) {
        toastText = text
        toastVisible = true
        toastTimer.interval = ms || 2200
        toastTimer.restart()
    }

    // --------------------------------------------------------------- bediening

    function playPaths(paths, index, shuffle) {
        if (!paths || paths.length === 0)
            return
        leaveRadio()
        pendingSeek = 0
        queue.play(paths, index === undefined ? 0 : index, shuffle === true)
        startOutput(true)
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
        leaveRadio()
        startOutput(false)
    }

    property bool ownPause: false
    function pause() {
        ownPause = media.playbackState === MediaPlayer.PlayingState
        changing = false
        skipTimer.stop()
        media.pause()
        if (casting)
            cast.pause()
    }

    function toggle() {
        if (isPlaying) {
            eventLog.add("pause")
            pause()
        } else {
            play()
        }
    }

    function next() {
        var wasPlaying = playingSteady
        pendingSeek = 0
        if (queue.next(false)) {
            if (wasPlaying) {
                beginChange()
                startOutput(true)
            }
        } else {
            notify(Lang.t("Einde van de lijst", "End of the list"))
        }
    }

    function previous() {
        var wasPlaying = playingSteady
        if (position > 3000) {
            seekTo(0)
            return
        }
        pendingSeek = 0
        if (queue.previous()) {
            if (wasPlaying) {
                beginChange()
                startOutput(true)
            }
        } else {
            seekTo(0)
        }
    }

    function seekBy(ms) {
        if (!hasTrack)
            return
        var target = Math.max(0, position + ms)
        if (duration > 0)
            target = Math.min(target, duration - 500)
        seekTo(target)
    }

    function seekTo(ms) {
        if (!hasTrack)
            return
        ms = Math.max(0, ms)
        if (castHere)
            cast.seek(ms)
        else if (casting || pendingSeek > 0 && !isPlaying)
            pendingSeek = ms
        else
            media.seek(ms)
    }

    function trackEnded() {
        if (queue.repeatMode === 2) {
            if (!casting)
                media.seek(0)
            startOutput(true)
            return
        }
        if (queue.next(true)) {
            startOutput(true)
        } else {
            // Einde van de wachtrij: terug naar het eerste nummer, gestopt
            eventLog.add("end")
            queue.jumpTo(0)
            stopOutput()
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

    function outputName() {
        return casting || cast.connecting ? cast.deviceName : Lang.t("Deze telefoon", "This phone")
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

    // Knoppen die voor muziek én radio gelden
    function anyToggle() {
        if (radioMode)
            fm.toggle()
        else
            toggle()
    }
    function anyNext() {
        if (radioMode)
            fm.stepStation(1)
        else
            next()
    }
    function anyPrevious() {
        if (radioMode)
            fm.stepStation(-1)
        else
            previous()
    }
    function anyPlay() {
        if (radioMode)
            fm.start()
        else
            play()
    }
    function anyPause() {
        if (radioMode)
            fm.stop()
        else
            pause()
    }

    // Het systeem of een andere app wil even geluid maken op de telefoon.
    // Speelt de muziek op een speaker, dan zit die daar niet bij in de weg.
    function systemPause(what) {
        if (casting && !radioMode) {
            eventLog.add("sysignored", what)
            return
        }
        eventLog.add("syspause", what)
        anyPause()
    }

    function requestNowPlaying() {
        if (radioMode)
            radioRequested()
        else if (hasTrack)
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
            anyToggle()
            return true
        case Qt.Key_4:
        case Qt.Key_MediaPrevious:
            anyPrevious()
            return true
        case Qt.Key_6:
        case Qt.Key_MediaNext:
            anyNext()
            return true
        case Qt.Key_1:
            if (radioMode)
                fm.seek(-1)
            else
                seekBy(-10000)
            return true
        case Qt.Key_3:
            if (radioMode)
                fm.seek(1)
            else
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
            anyPause()
            return true
        }
        return false
    }
}
