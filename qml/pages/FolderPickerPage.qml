import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../i18n"

// Kies een map om aan de muziekmappen toe te voegen. Blader met OK/▶ naar binnen,
// Terug/◀ gaat een map omhoog, "✓ Kies deze map" bevestigt.
RetroPage {
    id: page
    pageTitle: folder ? folderName(folder) : Lang.t("Map toevoegen", "Add folder")
    focusTarget: list

    property string folder: ""      // leeg = beginlijst (telefoon, geheugenkaart)
    property Item returnPage: null  // hierheen terug na kiezen

    function folderName(p) {
        var i = p.lastIndexOf("/")
        return i >= 0 && i < p.length - 1 ? p.substring(i + 1) : p
    }

    function reload() {
        var items = []
        if (folder === "") {
            items = library.pickerRoots()
        } else {
            items.push({ kind: "choose", title: Lang.t("✓ Kies deze map", "✓ Choose this folder"), subtitle: folder, value: "" })
            items = items.concat(library.subfolders(folder))
        }
        list.items = items
        list.currentIndex = 0
    }

    function choose() {
        var inside = library.coveringFolder(folder)
        if (inside !== "") {
            Player.notify(Lang.t("Staat er al in, via: ", "Already included via: ") + inside)
            return
        }
        library.addMusicFolder(folder)
        Player.notify(Lang.t("Toegevoegd: ", "Added: ") + folderName(folder))
        if (returnPage)
            pageStack.pop(returnPage)
        else
            pageStack.pop()
    }

    Component.onCompleted: reload()

    RetroList {
        id: list
        anchors.fill: parent
        emptyText: Lang.t("Geen mappen", "No folders")
        onActivated: {
            switch (item.kind) {
            case "choose":
                page.choose()
                break
            case "folder":
                pageStack.push(Qt.resolvedUrl("FolderPickerPage.qml"),
                               { folder: item.path, returnPage: page.returnPage })
                break
            }
        }
    }
}
