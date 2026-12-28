import QtQuick 2.0
import QtMultimedia 5.0
import Nemo.Configuration 1.0
import "."
import "../i18n"

// De FM-radio: afstemmen, zoeken en opgeslagen zenders.
// Wordt één keer gemaakt in harbour-retrotunes.qml en is overal bereikbaar als Player.fm.
// Frequenties zijn hier in kHz (92600 = 92,6 MHz).
Item {
    id: fm

    readonly property int minFreq: 87500
    readonly property int maxFreq: 108000

    property bool on: false                 // de radio staat aan (ook tijdens een gesprek)
    readonly property bool playing: on && tuner !== null && tuner.state === Radio.ActiveState
    property bool missing: false            // dit toestel heeft geen FM-radio
    property int freq: clampFreq(Number(freqSetting.value))
    readonly property var tuner: loader.item
    readonly property bool searching: playing && tuner.searching && !scanning
    // radioInfo leest de chip zelf uit; de plugin is de terugval. Zet tuner.stereoMode nooit:
    // op MediaTek is de standaardstand al stereo en dwingt "ForceStereo" juist mono af.
    readonly property string stereoText: !playing ? ""
                                       : radioInfo.stereoKnown ? (radioInfo.stereo ? "Stereo" : "Mono")
                                       : tuner.stereo ? "Stereo" : ""

    // RDS: wat de zender zelf meestuurt
    readonly property string rdsName: !playing ? "" : radioInfo.name || (tuner.radioData ? String(tuner.radioData.stationName || "").trim() : "")
    readonly property string radioText: !playing ? "" : radioInfo.text || (tuner.radioData ? String(tuner.radioData.radioText || "").trim() : "")
    readonly property string genre: playing ? genreName(radioInfo.programType) : ""

    // Opgeslagen zenders: [{ nr: 1, freq: 92600, name: "NPO Radio 2" }, ...], op nummer gesorteerd
    readonly property var stations: parse(stationsSetting.value)
    readonly property var current: stationAt(freq)
    readonly property string frequencyText: format(freq) + " MHz"
    readonly property string title: current && current.name ? current.name : (rdsName !== "" ? rdsName : "FM " + frequencyText)

    // Zoeken over de hele band
    property bool scanning: false
    property bool scanPending: false
    property var found: []                  // gevonden frequenties
    property var foundNames: ({})           // namen die intussen via RDS bekend zijn
    property int scanReturn: 0

    ConfigurationValue {
        id: stationsSetting
        key: "/apps/harbour-retrotunes/radioStations"
        defaultValue: "[]"
    }
    ConfigurationValue {
        id: freqSetting
        key: "/apps/harbour-retrotunes/radioFrequency"
        defaultValue: 87500
    }

    // Pas bij het eerste gebruik aanmaken, zodat de radiochip anders met rust blijft
    Loader {
        id: loader
        active: false
        sourceComponent: Radio {
            onStateChanged: {
                if (state === Radio.ActiveState) {
                    frequency = fm.freq * 1000
                    radioAudio.openRoute()
                    if (fm.scanPending)
                        scanStart.restart()
                }
            }
            onFrequencyChanged: {
                if (!fm.scanning && !tuneTimer.running && frequency > 0)
                    fm.setFreq(Math.round(frequency / 100000) * 100)
            }
            onStationFound: fm.addFound(Math.round(frequency / 100000) * 100)
            onSearchingChanged: if (!searching && fm.scanning) scanEnd.restart()
        }
    }

    Connections {
        target: radioAudio
        onGrantedChanged: {
            if (!fm.on || !fm.tuner)
                return
            if (radioAudio.granted) {
                fm.tuner.frequency = fm.freq * 1000
                fm.tuner.start()
                openTimer.restart()
            } else {
                // Gesprek of wekker: even stil, daarna gaat de radio vanzelf verder
                fm.endScan()
                radioAudio.closeRoute()
                fm.tuner.stop()
            }
        }
        onDenied: {
            if (fm.on) {
                fm.stop()
                Player.notify(Lang.t("Het geluid is nu bezet", "The sound is in use right now"))
            }
        }
    }

    // Meldt de radiochip zich niet, dan is er iets mis
    Timer {
        id: openTimer
        interval: 6000
        onTriggered: {
            if (fm.on && radioAudio.granted && !fm.playing) {
                fm.stop()
                Player.notify(Lang.t("De FM-radio start niet", "The FM radio does not start"))
            }
        }
    }

    // Snel achter elkaar afstemmen: alleen de laatste stap naar de chip sturen
    Timer {
        id: tuneTimer
        interval: 150
        onTriggered: if (fm.tuner) fm.tuner.frequency = fm.freq * 1000
    }
    Timer {
        id: saveFreqTimer
        interval: 1500
        onTriggered: freqSetting.value = fm.freq
    }
    // Wat de zender meestuurt: elke seconde kijken
    Timer {
        interval: 1000
        repeat: true
        running: fm.playing && !fm.searching && !fm.scanning && !tuneTimer.running
        onTriggered: radioInfo.poll()
    }
    // Even wachten, zodat de plugin de chip eerst uitzet
    Timer { id: closeInfo; interval: 0; onTriggered: if (!fm.playing) radioInfo.close() }
    onPlayingChanged: if (!playing) closeInfo.restart()
    onFreqChanged: radioInfo.reset()

    Timer { id: scanStart; interval: 500; onTriggered: fm.scan() }
    Timer { id: scanEnd; interval: 50; onTriggered: fm.endScan() }
    Timer { id: scanLimit; interval: 120000; onTriggered: fm.endScan() }

    // Opgeslagen zonder naam: de RDS-naam overnemen als die even hetzelfde blijft
    // (sommige zenders laten er een lopende tekst in voorbijkomen)
    Timer {
        id: nameTimer
        interval: 5000
        onTriggered: if (fm.current && fm.current.name === "" && fm.rdsName !== "") fm.rename(fm.current.nr, fm.rdsName)
    }

    // Naam onthouden zodra een gevonden zender zich via RDS meldt
    onRdsNameChanged: {
        if (rdsName !== "")
            nameTimer.restart()
        else
            nameTimer.stop()
        if (rdsName === "" || scanning || tuneTimer.running || foundNames[freq] === rdsName)
            return
        var n = {}
        for (var k in foundNames)
            n[k] = foundNames[k]
        n[freq] = rdsName
        foundNames = n
    }

    // --------------------------------------------------------------- hulpjes
    function clampFreq(f) {
        return isNaN(f) || f < minFreq || f > maxFreq ? minFreq : Math.round(f / 100) * 100
    }
    function format(f) {
        var s = (f / 1000).toFixed(1)
        return Lang.english ? s : s.replace(".", ",")
    }
    // Soort programma volgens RDS
    function genreName(type) {
        var names = [
            ["", ""], ["Nieuws", "News"], ["Actualiteiten", "Current affairs"], ["Informatie", "Information"],
            ["Sport", "Sport"], ["Educatie", "Education"], ["Drama", "Drama"], ["Cultuur", "Culture"],
            ["Wetenschap", "Science"], ["Gevarieerd", "Varied"], ["Pop", "Pop"], ["Rock", "Rock"],
            ["Easy listening", "Easy listening"], ["Licht klassiek", "Light classical"], ["Klassiek", "Classical"],
            ["Overige muziek", "Other music"], ["Weer", "Weather"], ["Financieel", "Finance"], ["Kinderen", "Children"],
            ["Maatschappij", "Social affairs"], ["Religie", "Religion"], ["Inbellen", "Phone-in"], ["Reizen", "Travel"],
            ["Vrije tijd", "Leisure"], ["Jazz", "Jazz"], ["Country", "Country"], ["Nationale muziek", "National music"],
            ["Oldies", "Oldies"], ["Folk", "Folk"], ["Documentaire", "Documentary"], ["", ""], ["", ""]
        ]
        return type > 0 && type < names.length ? Lang.t(names[type][0], names[type][1]) : ""
    }
    function setFreq(f) {
        f = clampFreq(f)
        if (f !== freq) {
            freq = f
            saveFreqTimer.restart()
        }
    }
    function parse(json) {
        var list = []
        try {
            var a = JSON.parse(String(json || "[]"))
            for (var i = 0; i < a.length; ++i)
                if (a[i].nr > 0 && a[i].freq >= minFreq && a[i].freq <= maxFreq)
                    list.push({ nr: a[i].nr, freq: a[i].freq, name: String(a[i].name || "") })
        } catch (e) {
            console.warn("FM-radio: zenderlijst onleesbaar", e)
        }
        list.sort(function(x, y) { return x.nr - y.nr })
        return list
    }
    function store(list) {
        stationsSetting.value = JSON.stringify(list)
    }
    function stationAt(f) {
        for (var i = 0; i < stations.length; ++i)
            if (stations[i].freq === f)
                return stations[i]
        return null
    }
    function stationNr(nr) {
        for (var i = 0; i < stations.length; ++i)
            if (stations[i].nr === nr)
                return stations[i]
        return null
    }
    function label(station) {
        return station.name !== "" ? station.name : "FM " + format(station.freq)
    }

    // --------------------------------------------------------------- aan en uit
    function start() {
        if (on)
            return
        loader.active = true
        if (!tuner || !tuner.isAvailable()) {
            missing = true
            Player.notify(Lang.t("Geen FM-radio gevonden", "No FM radio found"))
            return
        }
        missing = false
        Player.pause()
        Player.radioMode = true
        on = true
        if (radioAudio.granted)
            tuner.start()
        else
            radioAudio.acquire()
    }
    function stop() {
        if (!on)
            return
        endScan()
        scanPending = false
        openTimer.stop()
        on = false
        radioAudio.release()
        tuner.stop()
    }
    function toggle() {
        if (on)
            stop()
        else
            start()
    }

    // --------------------------------------------------------------- afstemmen
    function tune(f) {
        endScan()
        if (tuner && tuner.searching)
            tuner.cancelScan()
        setFreq(f)
        tuneTimer.restart()
    }
    function step(direction) {
        var f = freq + direction * 100
        tune(f > maxFreq ? minFreq : (f < minFreq ? maxFreq : f))
    }
    // Volgende zender met ontvangst
    function seek(direction) {
        if (!playing) {
            Player.notify(Lang.t("Zet eerst de radio aan", "Turn the radio on first"))
            return
        }
        if (scanning)
            return
        if (direction > 0)
            tuner.scanUp()
        else
            tuner.scanDown()
    }
    // Vorige/volgende opgeslagen zender
    function stepStation(direction) {
        if (stations.length === 0) {
            Player.notify(Lang.t("Nog geen zenders opgeslagen", "No stations saved yet"))
            return
        }
        var i = -1
        for (var k = 0; k < stations.length; ++k)
            if (stations[k].freq === freq)
                i = k
        if (i < 0)
            i = direction > 0 ? 0 : stations.length - 1
        else
            i = (i + direction + stations.length) % stations.length
        tune(stations[i].freq)
    }
    function recall(nr) {
        var s = stationNr(nr)
        if (!s) {
            Player.notify(Lang.t("Nummer " + nr + " is leeg. Houd " + nr + " ingedrukt om op te slaan",
                                 "Number " + nr + " is empty. Hold " + nr + " to save"))
            return
        }
        tune(s.freq)
        start()
    }

    // --------------------------------------------------------------- zenders opslaan
    function firstFree() {
        var nr = 1
        while (stationNr(nr))
            ++nr
        return nr
    }
    // nr 0 = het eerste vrije nummer
    function save(f, nr, quiet) {
        var old = stationAt(f)
        if (!nr) {
            if (old) {
                if (!quiet)
                    Player.notify(Lang.t("Staat al onder nummer ", "Already saved as number ") + old.nr)
                return false
            }
            nr = firstFree()
        }
        var name = old && old.name ? old.name : (f === freq && rdsName !== "" ? rdsName : (foundNames[f] || ""))
        // Eén zender staat maar op één nummer
        var list = stations.filter(function(s) { return s.nr !== nr && s.freq !== f })
        list.push({ nr: nr, freq: f, name: name })
        store(list)
        if (!quiet)
            Player.notify(Lang.t("Opgeslagen onder ", "Saved as ") + nr + ": " + (name || format(f)))
        return true
    }
    function remove(nr) {
        store(stations.filter(function(s) { return s.nr !== nr }))
        Player.notify(Lang.t("Zender verwijderd", "Station removed"))
    }
    function rename(nr, name) {
        store(stations.map(function(s) {
            return s.nr === nr ? { nr: s.nr, freq: s.freq, name: name } : s
        }))
    }

    // --------------------------------------------------------------- hele band zoeken
    function scan() {
        if (scanning)
            return
        if (!playing) {
            scanPending = true
            start()
            if (!on)
                scanPending = false
            return
        }
        scanPending = false
        if (tuner.searching)
            tuner.cancelScan()
        found = []
        scanReturn = freq
        scanning = true
        scanLimit.restart()
        tuner.searchAllStations(Radio.SearchFast)
    }
    function addFound(f) {
        if (!scanning || f < minFreq || f > maxFreq || found.indexOf(f) >= 0)
            return
        found = found.concat([f]).sort(function(a, b) { return a - b })
    }
    // Klaar of afgebroken: terug naar de zender waar we waren
    function endScan() {
        if (!scanning)
            return
        scanLimit.stop()
        if (tuner && tuner.searching)
            tuner.cancelScan()
        scanning = false
        tuneTimer.restart()
    }
    function saveAllFound() {
        var n = 0
        var list = stations.slice()
        for (var i = 0; i < found.length; ++i) {
            if (stationAt(found[i]))
                continue
            var nr = 1
            while (list.some(function(s) { return s.nr === nr }))
                ++nr
            list.push({ nr: nr, freq: found[i], name: foundNames[found[i]] || "" })
            ++n
        }
        store(list)
        Player.notify(n === 1 ? Lang.t("1 zender opgeslagen", "1 station saved") : n + Lang.t(" zenders opgeslagen", " stations saved"))
    }

    Component.onCompleted: Player.fm = fm
    Component.onDestruction: {
        if (saveFreqTimer.running)
            freqSetting.value = freq
        stop()
    }
}
