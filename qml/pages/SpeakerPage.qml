import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

// Kiezen waar de muziek speelt: deze telefoon of een Nest / Cast-speaker op de wifi.
RetroPage {
    id: page
    pageTitle: cast.searching ? Lang.t("Speakers zoeken...", "Finding speakers...") : Lang.t("Speel af op", "Play on")
    focusTarget: list

    // Gekozen en gelukt: vanzelf terug naar het vorige scherm
    property string chosen: ""
    Timer {
        id: doneTimer
        interval: 400
        onTriggered: if (page.status === PageStatus.Active) pageStack.pop()
    }

    function build() {
        var a = [{ id: "device", device: "", title: Lang.t("Deze telefoon", "This phone"),
                   value: Player.casting || cast.connecting ? "" : "♪" }]
        var found = cast.devices
        for (var i = 0; i < found.length; ++i) {
            var d = found[i]
            var here = d.id === cast.deviceId
            a.push({ id: "device", device: d.id, title: d.name,
                     subtitle: here && cast.connecting ? Lang.t("Verbinden...", "Connecting...") : d.model,
                     value: here && cast.connected ? "♪" : "" })
        }
        if (!cast.searching)
            a.push({ id: "again", title: Lang.t("Opnieuw zoeken", "Search again"),
                     subtitle: found.length === 0 ? Lang.t("Niets gevonden. Staat wifi aan?", "Nothing found. Is Wi-Fi on?") : "" })
        // Dezelfde regel gekozen houden als er een speaker bij komt
        var old = list.currentItem_()
        var keep = 0
        for (var k = 0; old && k < a.length; ++k)
            if (a[k].id === old.id && a[k].device === old.device)
                keep = k
        list.items = a
        list.currentIndex = keep
    }

    Component.onCompleted: {
        cast.search()
        build()
    }
    Component.onDestruction: cast.stopSearch()

    Connections {
        target: cast
        onDevicesChanged: page.build()
        onSearchingChanged: page.build()
        onStateChanged: {
            page.build()
            if (page.chosen !== "" && cast.connected && cast.deviceId === page.chosen)
                doneTimer.restart()
        }
    }

    RetroList {
        id: list
        anchors.fill: parent
        onActivated: {
            if (item.id === "again")
                cast.search()
            else {
                page.chosen = item.device
                Player.playOn(item.device)
                if (item.device === "" || cast.connected && cast.deviceId === item.device)
                    doneTimer.restart()
            }
        }
    }
}
