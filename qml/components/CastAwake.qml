import QtQuick 2.0
import Nemo.KeepAlive 1.2
import "."

// Houdt de processor wakker (scherm mag uit) zolang de muziek op een speaker staat.
// Wordt via een Loader geladen: ontbreekt Nemo.KeepAlive, dan werkt de rest gewoon.
KeepAlive {
    enabled: Player.casting
}
