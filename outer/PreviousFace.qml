import QtQuick 2.6
import Nemo.Configuration 1.0

// Het buitenscherm dat was ingesteld voordat RetroTunes het overnam
Item {
    readonly property string path: String(previous.value || "")
    ConfigurationValue {
        id: previous
        key: "/apps/harbour-retrotunes/outerPrevious"
        defaultValue: ""
    }
}
