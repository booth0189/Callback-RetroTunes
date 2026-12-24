import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

// Mappen waar de app muziek zoekt: toevoegen, verwijderen, standaard herstellen.
// Verwijderen haalt een map alleen uit de app, de bestanden blijven staan.
RetroPage {
    id: page
    pageTitle: Lang.t("Muziekmappen", "Music folders")
    focusTarget: list

    function songs(n) {
        return n === 1 ? Lang.t("1 nummer", "1 song") : n + Lang.t(" nummers", " songs")
    }

    function reload() {
        var keep = list.currentIndex
        var items = [{ kind: "add", title: Lang.t("+ Map toevoegen", "+ Add folder") }]
        var folders = library.musicFolders()
        for (var i = 0; i < folders.length; ++i) {
            var f = folders[i]
            items.push({ kind: "folder", path: f.path, title: f.title,
                         subtitle: (f.exists ? songs(f.count) : Lang.t("niet gevonden", "not found")) + " · " + f.path })
        }
        if (library.customFolders)
            items.push({ kind: "reset", title: Lang.t("Standaard herstellen", "Restore default"),
                         subtitle: Lang.t("Muziek, Downloads en geheugenkaart", "Music, Downloads and memory card") })
        list.items = items
        // Na verwijderen niet vanzelf op "Standaard herstellen" uitkomen
        list.currentIndex = Math.min(Math.max(0, keep), folders.length)
    }

    Component.onCompleted: reload()

    Connections {
        target: library
        onRootsChanged: page.reload()
        onLibraryChanged: page.reload()
    }

    function openFolder(item) {
        pageStack.push(Qt.resolvedUrl("ActionsPage.qml"), {
            item: item, context: "musicfolder", pageTitle: item.title })
    }

    RetroList {
        id: list
        anchors.fill: parent
        onActivated: {
            switch (item.kind) {
            case "add":
                pageStack.push(Qt.resolvedUrl("FolderPickerPage.qml"), { returnPage: page })
                break
            case "folder":
                page.openFolder(item)
                break
            case "reset":
                pageStack.push(Qt.resolvedUrl("ActionsPage.qml"), {
                    item: item, context: "resetfolders", pageTitle: item.title })
                break
            }
        }
        onOptionsRequested: if (item.kind === "folder") page.openFolder(item)
    }
}
