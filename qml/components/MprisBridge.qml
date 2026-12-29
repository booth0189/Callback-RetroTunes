import QtQuick 2.0
import Amber.Mpris 1.0
import "."
import "../i18n"

// Koppeling met het systeem (vergrendelscherm, koptelefoonknoppen, Bluetooth).
// Wordt via een Loader geladen: ontbreekt Amber.Mpris, dan werkt de app gewoon zonder.
MprisPlayer {
    serviceName: "retrotunes"
    identity: "RetroTunes"

    canControl: true
    readonly property bool radio: Player.radioMode && Player.fm !== null

    canGoNext: radio ? Player.fm.stations.length > 0 : queue.count > 0
    canGoPrevious: canGoNext
    canPause: radio || Player.hasTrack
    canPlay: true
    canSeek: false

    playbackStatus: radio ? (Player.fm.on ? Mpris.Playing : Mpris.Paused) : Player.playingSteady ? Mpris.Playing : (Player.hasTrack ? Mpris.Paused : Mpris.Stopped)

    metaData {
        title: radio ? Player.fm.title : (Player.currentInfo.title || "")
        contributingArtist: radio ? (Player.fm.radioText || (Player.fm.title.indexOf("FM ") === 0 ? Lang.t("FM-radio", "FM radio") : "FM " + Player.fm.frequencyText)) : (Player.currentInfo.artist || "")
        albumTitle: radio ? Lang.t("FM-radio", "FM radio") : (Player.currentInfo.album || "")
        artUrl: radio ? "" : Player.artUrl
    }

    onPlayRequested: Player.anyPlay()
    // De knop op het vergrendelscherm stuurt PlayPause. Een losse Pause of Stop komt van het
    // systeem of een andere app die geluid wil maken.
    onPauseRequested: Player.systemPause("Pause")
    onPlayPauseRequested: Player.anyToggle()
    onStopRequested: Player.systemPause("Stop")
    onNextRequested: Player.anyNext()
    onPreviousRequested: Player.anyPrevious()
}
