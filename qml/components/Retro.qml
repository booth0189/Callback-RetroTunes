pragma Singleton
import QtQuick 2.0
import Sailfish.Silica 1.0
import Nemo.Configuration 1.0
import "../i18n"

// Uiterlijk en instellingen van de app.
QtObject {
    id: retro

    // ------------------------------------------------------------ instellingen
    property ConfigurationValue themeSetting: ConfigurationValue {
        key: "/apps/harbour-retrotunes/theme"
        defaultValue: "c64"
    }
    property ConfigurationValue retroCoversSetting: ConfigurationValue {
        key: "/apps/harbour-retrotunes/retroCovers"
        defaultValue: true
    }
    property ConfigurationValue scanlinesSetting: ConfigurationValue {
        key: "/apps/harbour-retrotunes/scanlines"
        defaultValue: true
    }
    property ConfigurationValue hintsSetting: ConfigurationValue {
        key: "/apps/harbour-retrotunes/hints"
        defaultValue: true
    }

    property ConfigurationValue cassetteSetting: ConfigurationValue {
        key: "/apps/harbour-retrotunes/cassette"
        defaultValue: true
    }
    // Buitenscherm van de 8020
    property ConfigurationValue outerSetting: ConfigurationValue {
        key: "/apps/harbour-retrotunes/outer"
        defaultValue: true
    }
    // Albums als lijst of als raster
    property ConfigurationValue albumGridSetting: ConfigurationValue {
        key: "/apps/harbour-retrotunes/albumGrid"
        defaultValue: false
    }
    readonly property bool albumGrid: albumGridSetting.value === true || albumGridSetting.value === "true"
    readonly property bool outer: outerSetting.value === true || outerSetting.value === "true"
    readonly property bool cassette: cassetteSetting.value === true || cassetteSetting.value === "true"
    readonly property bool retroCovers: retroCoversSetting.value === true || retroCoversSetting.value === "true"
    readonly property bool scanlines: scanlinesSetting.value === true || scanlinesSetting.value === "true"
    readonly property bool hints: hintsSetting.value === true || hintsSetting.value === "true"

    // ------------------------------------------------------------ hoofdmenu
    // Verborgen onderdelen, gescheiden door komma's (bv. "genres,folders")
    property ConfigurationValue hiddenMenuSetting: ConfigurationValue {
        key: "/apps/harbour-retrotunes/hiddenMenu"
        defaultValue: ""
    }
    readonly property string hiddenMenu: String(hiddenMenuSetting.value || "")
    // Alles behalve Instellingen, want dat blijft altijd zichtbaar
    readonly property var menuActions: ["now", "playlists", "artists", "albums", "songs",
                                        "genres", "folders", "radio", "search", "shuffle"]

    function menuTitle(action) {
        switch (action) {
        case "now": return Lang.t("Nu speelt", "Now playing")
        case "playlists": return "Playlists"
        case "artists": return Lang.t("Artiesten", "Artists")
        case "albums": return "Albums"
        case "songs": return Lang.t("Nummers", "Songs")
        case "genres": return "Genres"
        case "folders": return Lang.t("Mappen", "Folders")
        case "radio": return Lang.t("FM-radio", "FM radio")
        case "search": return Lang.t("Zoeken", "Search")
        case "shuffle": return Lang.t("Shuffle alle nummers", "Shuffle all songs")
        case "settings": return Lang.t("Instellingen", "Settings")
        }
        return action
    }

    function menuVisible(action) {
        return hiddenMenu.split(",").indexOf(action) < 0
    }

    function menuVisibleCount() {
        return menuActions.filter(menuVisible).length
    }

    function toggleMenu(action) {
        hiddenMenuSetting.value = menuActions.filter(function(a) {
            return a === action ? menuVisible(a) : !menuVisible(a)
        }).join(",")
    }

    // ------------------------------------------------------------ kleuren
    readonly property var themes: ({
        "c64":   { name: "Commodore 64", bg: "#352879", fg: "#a5a0ff", dim: "#7469c4", tapeEdge: "#a5a0ff" },
        "amber": { name: "Amber monitor", bg: "#140c00", fg: "#ffb000", dim: "#8a5f00" },
        "green": { name: "Groene fosfor", nameEn: "Green phosphor", bg: "#021404", fg: "#33ff66", dim: "#1a8a36" },
        "lcd":   { name: "Zakrekenmachine LCD", nameEn: "Calculator LCD", bg: "#b6c39a", fg: "#1e2a1a", dim: "#5d6b52" }
    })
    readonly property var themeOrder: ["c64", "amber", "green", "lcd"]

    readonly property var pal: themes[themeSetting.value] !== undefined ? themes[themeSetting.value] : themes["c64"]
    readonly property color bg: pal.bg
    readonly property color fg: pal.fg
    readonly property color dim: pal.dim
    readonly property string themeName: Lang.t(pal.name, pal.nameEn || pal.name)

    function nextTheme() {
        var i = themeOrder.indexOf(themeSetting.value)
        themeSetting.value = themeOrder[(i + 1) % themeOrder.length]
    }

    // Bron voor albumhoezen via de C++ image provider
    function coverSource(key) {
        if (!key)
            return ""
        var mode = retroCovers ? String(pal.fg).substring(1) : "n"
        return "image://cover/" + mode + "/" + key
    }

    // ------------------------------------------------------------ maten
    // Ontworpen voor 480 x 640; schaalt mee op andere schermen.
    readonly property real unit: Math.max(0.5, Math.min(Screen.width / 480, Screen.height / 640))
    readonly property int margin: Math.round(12 * unit)
    readonly property int headerHeight: Math.round(50 * unit)
    readonly property int rowHeight: Math.round(58 * unit)
    readonly property int rowHeightTall: Math.round(70 * unit)
    readonly property int fontLarge: Math.round(30 * unit)
    readonly property int font: Math.round(24 * unit)
    readonly property int fontSmall: Math.round(18 * unit)
    readonly property int line: Math.max(2, Math.round(2 * unit))
    readonly property string fontFamily: "Monospace"
}
