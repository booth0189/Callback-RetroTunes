import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

CoverBackground {
    Rectangle {
        anchors.fill: parent
        color: Retro.bg
    }

    Image {
        id: art
        anchors { top: parent.top; horizontalCenter: parent.horizontalCenter; topMargin: Theme.paddingLarge }
        width: parent.width * 0.6
        height: width
        sourceSize { width: width; height: height }
        smooth: !Retro.retroCovers
        source: Retro.coverSource(Player.currentInfo.coverKey)
        visible: status === Image.Ready && !Player.radioMode
    }

    Text {
        anchors.centerIn: art
        visible: Player.radioMode
        color: Retro.fg
        font { family: Retro.fontFamily; pixelSize: Theme.fontSizeExtraLarge; bold: true }
        text: Player.radioMode ? Player.fm.format(Player.fm.freq) : ""
    }

    Column {
        anchors { top: art.bottom; left: parent.left; right: parent.right; margins: Theme.paddingMedium }
        spacing: Theme.paddingSmall
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            color: Retro.fg
            font { family: Retro.fontFamily; pixelSize: Theme.fontSizeSmall; bold: true }
            text: Player.radioMode ? Player.fm.title : (Player.hasTrack ? (Player.currentInfo.title || "") : "RetroTunes")
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            color: Retro.dim
            font { family: Retro.fontFamily; pixelSize: Theme.fontSizeExtraSmall }
            text: Player.radioMode ? Lang.t("FM-radio", "FM radio") : (Player.currentInfo.artist || "")
        }
    }

    CoverActionList {
        enabled: Player.hasTrack || Player.radioMode
        CoverAction {
            iconSource: "image://theme/icon-cover-previous-song"
            onTriggered: Player.anyPrevious()
        }
        CoverAction {
            iconSource: Player.isPlaying || Player.radioOn ? "image://theme/icon-cover-pause" : "image://theme/icon-cover-play"
            onTriggered: Player.anyToggle()
        }
        CoverAction {
            iconSource: "image://theme/icon-cover-next-song"
            onTriggered: Player.anyNext()
        }
    }
}
