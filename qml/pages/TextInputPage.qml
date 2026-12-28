import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

// Tekst invoeren: zoeken, playlist aanmaken of hernoemen.
RetroPage {
    id: page
    focusTarget: field

    property string purpose: "search"   // search | newPlaylist | newPlaylistAdd | rename | station
    property string initialText: ""
    property string oldName: ""
    property int stationNr: 0
    property var paths: []

    function accept() {
        var t = field.text.trim()
        if (t === "") {
            Player.notify(Lang.t("Typ eerst iets", "Type something first"))
            return
        }
        if (purpose === "search") {
            pageStack.replace(Qt.resolvedUrl("BrowsePage.qml"), { mode: "search", query: t, pageTitle: Lang.t("Zoek: ", "Search: ") + t })
        } else if (purpose === "newPlaylist" || purpose === "newPlaylistAdd") {
            if (!playlists.create(t)) {
                Player.notify(playlists.exists(t) ? Lang.t("Die naam bestaat al", "That name already exists") : Lang.t("Kan playlist niet maken", "Cannot create playlist"))
                return
            }
            if (purpose === "newPlaylistAdd" && paths.length > 0) {
                playlists.addTracks(t, paths)
                Player.notify(paths.length === 1 ? Lang.t("1 nummer toegevoegd aan ", "1 song added to ") + t : paths.length + Lang.t(" nummers toegevoegd aan ", " songs added to ") + t)
            } else {
                Player.notify("Playlist '" + t + Lang.t("' gemaakt", "' created"))
            }
            pageStack.pop()
        } else if (purpose === "station") {
            Player.fm.rename(stationNr, t)
            pageStack.pop()
        } else if (purpose === "rename") {
            if (t === oldName) {
                pageStack.pop()
                return
            }
            if (!playlists.rename(oldName, t)) {
                Player.notify(playlists.exists(t) ? Lang.t("Die naam bestaat al", "That name already exists") : Lang.t("Hernoemen mislukt", "Rename failed"))
                return
            }
            pageStack.pop()
        }
    }

    Column {
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Retro.margin * 2 }
        spacing: Retro.margin * 2

        Text {
            width: parent.width
            wrapMode: Text.Wrap
            color: Retro.fg
            font { family: Retro.fontFamily; pixelSize: Retro.font }
            text: page.purpose === "search" ? Lang.t("Zoek op titel, artiest of album:", "Search title, artist or album:") : page.purpose === "station" ? Lang.t("Naam van de zender:", "Station name:")
                : Lang.t("Naam van de playlist:", "Playlist name:")
        }

        Rectangle {
            width: parent.width
            height: Retro.rowHeight
            color: "transparent"
            border { color: Retro.fg; width: Retro.line }

            TextInput {
                id: field
                anchors { fill: parent; leftMargin: Retro.margin; rightMargin: Retro.margin }
                verticalAlignment: TextInput.AlignVCenter
                color: Retro.fg
                selectionColor: Retro.fg
                selectedTextColor: Retro.bg
                font { family: Retro.fontFamily; pixelSize: Retro.font }
                text: page.initialText
                clip: true
                inputMethodHints: Qt.ImhNoPredictiveText
                cursorDelegate: Rectangle {
                    width: Math.round(12 * Retro.unit)
                    color: Retro.fg
                    SequentialAnimation on opacity {
                        loops: Animation.Infinite
                        NumberAnimation { to: 0; duration: 0 }
                        PauseAnimation { duration: 500 }
                        NumberAnimation { to: 1; duration: 0 }
                        PauseAnimation { duration: 500 }
                    }
                }

                Keys.onReturnPressed: page.accept()
                Keys.onEnterPressed: page.accept()
                Keys.onPressed: {
                    // Qt.Key_Back handelt Sailfish zelf af, zie RetroList.qml
                    if (event.key === Qt.Key_Escape
                            || (event.key === Qt.Key_Backspace && text.length === 0 && !event.isAutoRepeat)) {
                        pageStack.pop()
                        event.accepted = true
                    }
                }
            }
        }

        Row {
            spacing: Retro.margin
            RetroButton {
                text: "OK"
                fontSize: Retro.font
                onClicked: page.accept()
            }
            RetroButton {
                text: Lang.t("Annuleer", "Cancel")
                fontSize: Retro.font
                implicitWidth: Math.round(170 * Retro.unit)
                onClicked: pageStack.pop()
            }
        }

        Text {
            width: parent.width
            wrapMode: Text.Wrap
            color: Retro.dim
            font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
            text: Lang.t("OK = bevestigen · Terug = annuleren", "OK = confirm · Back = cancel")
        }
    }
}
