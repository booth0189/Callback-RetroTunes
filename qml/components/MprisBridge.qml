import QtQuick 2.0
import Amber.Mpris 1.0
import "."

// Koppeling met het systeem (vergrendelscherm, koptelefoonknoppen, Bluetooth).
// Wordt via een Loader geladen: ontbreekt Amber.Mpris, dan werkt de app gewoon zonder.
MprisPlayer {
    serviceName: "retrotunes"
    identity: "RetroTunes"

    canControl: true
    canGoNext: queue.count > 0
    canGoPrevious: queue.count > 0
    canPause: Player.hasTrack
    canPlay: true
    canSeek: false

    playbackStatus: Player.playingSteady ? Mpris.Playing : (Player.hasTrack ? Mpris.Paused : Mpris.Stopped)

    metaData {
        title: Player.currentInfo.title || ""
        contributingArtist: Player.currentInfo.artist || ""
        albumTitle: Player.currentInfo.album || ""
        artUrl: Player.artUrl
    }

    onPlayRequested: Player.play()
    onPauseRequested: Player.pause()
    onPlayPauseRequested: Player.toggle()
    onStopRequested: Player.pause()
    onNextRequested: Player.next()
    onPreviousRequested: Player.previous()
}
