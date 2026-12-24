import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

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
        visible: status === Image.Ready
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
            text: Player.hasTrack ? (Player.currentInfo.title || "") : "RetroTunes"
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            color: Retro.dim
            font { family: Retro.fontFamily; pixelSize: Theme.fontSizeExtraSmall }
            text: Player.currentInfo.artist || ""
        }
    }

    CoverActionList {
        enabled: Player.hasTrack
        CoverAction {
            iconSource: "image://theme/icon-cover-previous-song"
            onTriggered: Player.previous()
        }
        CoverAction {
            iconSource: Player.isPlaying ? "image://theme/icon-cover-pause" : "image://theme/icon-cover-play"
            onTriggered: Player.toggle()
        }
        CoverAction {
            iconSource: "image://theme/icon-cover-next-song"
            onTriggered: Player.next()
        }
    }
}
