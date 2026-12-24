pragma Singleton
import QtQuick 2.0
import Nemo.Configuration 1.0

// Taal van de app: Nederlands of Engels.
// Gebruik in de schermen: Lang.t("Nederlandse tekst", "English text")
QtObject {
    id: lang

    // "auto" = taal van de telefoon, anders "nl" of "en"
    property ConfigurationValue setting: ConfigurationValue {
        key: "/apps/harbour-retrotunes/language"
        defaultValue: "auto"
    }
    readonly property string systemLanguage: Qt.locale().name.substring(0, 2) === "nl" ? "nl" : "en"
    readonly property string current: setting.value === "nl" || setting.value === "en" ? setting.value : systemLanguage
    readonly property bool english: current === "en"

    function t(nl, en) {
        return english ? en : nl
    }

    function next() {
        setting.value = english ? "nl" : "en"
    }
}
