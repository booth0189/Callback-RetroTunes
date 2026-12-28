import QtQuick 2.0
import Sailfish.Silica 1.0
import "."

// Basis voor elk scherm: retro achtergrond, kopregel met titel/status/klok,
// meldingen onderin en (optioneel) scanlines.
Page {
    id: page

    property string pageTitle: ""
    property Item focusTarget: null
    default property alias content: contentArea.data

    allowedOrientations: Orientation.Portrait

    onStatusChanged: {
        if (status === PageStatus.Active && focusTarget)
            focusTarget.forceActiveFocus()
    }

    Rectangle {
        anchors.fill: parent
        color: Retro.bg
    }

    // ------------------------------------------------------------ kopregel
    Item {
        id: header
        anchors { top: parent.top; left: parent.left; right: parent.right }
        height: Retro.headerHeight

        Text {
            id: stateText
            anchors { left: parent.left; leftMargin: Retro.margin; verticalCenter: parent.verticalCenter }
            font { family: Retro.fontFamily; pixelSize: Retro.fontSmall; bold: true }
            color: Retro.fg
            text: Player.isPlaying || Player.radioOn ? "▶" : (Player.radioMode ? "■" : (Player.hasTrack ? "II" : ""))
            width: Math.round(30 * Retro.unit)
        }
        Text {
            anchors {
                left: stateText.right; right: clock.left
                leftMargin: Retro.margin / 2; rightMargin: Retro.margin / 2
                verticalCenter: parent.verticalCenter
            }
            horizontalAlignment: Text.AlignHCenter
            font { family: Retro.fontFamily; pixelSize: Retro.font; bold: true }
            color: Retro.fg
            elide: Text.ElideRight
            text: page.pageTitle
        }
        Text {
            id: clock
            anchors { right: parent.right; rightMargin: Retro.margin; verticalCenter: parent.verticalCenter }
            font { family: Retro.fontFamily; pixelSize: Retro.fontSmall }
            color: Retro.fg
            text: Qt.formatTime(new Date(), "HH:mm")
            Timer {
                interval: 15000
                repeat: true
                running: Qt.application.active
                triggeredOnStart: true
                onTriggered: clock.text = Qt.formatTime(new Date(), "HH:mm")
            }
        }
        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: Retro.line
            color: Retro.fg
        }
    }

    Item {
        id: contentArea
        anchors { top: header.bottom; left: parent.left; right: parent.right; bottom: parent.bottom }
    }

    // ------------------------------------------------------------ melding
    Rectangle {
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: Retro.margin * 2 }
        width: Math.min(parent.width - 2 * Retro.margin, toast.implicitWidth + 2 * Retro.margin)
        height: toast.implicitHeight + Retro.margin
        color: Retro.fg
        border { color: Retro.bg; width: Retro.line }
        opacity: Player.toastVisible ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 150 } }
        Text {
            id: toast
            anchors.centerIn: parent
            width: Math.min(implicitWidth, page.width - 4 * Retro.margin)
            font { family: Retro.fontFamily; pixelSize: Retro.fontSmall; bold: true }
            color: Retro.bg
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            text: Player.toastText
        }
    }

    // ------------------------------------------------------------ scanlines
    ShaderEffect {
        anchors.fill: parent
        visible: Retro.scanlines
        enabled: false
        property real lines: height / Math.max(2, Math.round(3 * Retro.unit))
        fragmentShader: "
            varying highp vec2 qt_TexCoord0;
            uniform lowp float qt_Opacity;
            uniform highp float lines;
            void main() {
                highp float f = fract(qt_TexCoord0.y * lines);
                lowp float a = f < 0.34 ? 0.18 : 0.0;
                gl_FragColor = vec4(0.0, 0.0, 0.0, a) * qt_Opacity;
            }"
    }
}
