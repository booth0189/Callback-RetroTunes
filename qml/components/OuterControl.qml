import QtQuick 2.0
import Nemo.Configuration 1.0
import "."

// Zet het buitenscherm van de 8020 op ons eigen scherm (outer/OuterDisplay.qml)
// of terug op wat er eerst stond. Ons scherm laat zelf het vorige scherm zien
// zolang er geen muziek speelt.
Item {
    readonly property string ourFace: "/usr/share/harbour-retrotunes/outer/" + appVersion + "/OuterDisplay.qml"
    readonly property string stockFace: "/usr/share/feature-commodore/auxdisplay/AuxDisplay.qml"
    readonly property bool wanted: Retro.outer

    ConfigurationValue {
        id: view
        key: "/desktop/lipstick-jolla-home/aux_display_view"
    }
    ConfigurationValue {
        id: previous
        key: "/apps/harbour-retrotunes/outerPrevious"
        defaultValue: ""
    }

    function apply() {
        var current = String(view.value || "")
        var ours = current.indexOf("/harbour-retrotunes/") >= 0
        if (wanted) {
            if (!ours)
                previous.value = current
            if (current !== ourFace)
                view.value = ourFace
        } else if (ours) {
            view.value = previous.value ? previous.value : stockFace
        }
    }

    onWantedChanged: apply()
    Component.onCompleted: apply()
}
