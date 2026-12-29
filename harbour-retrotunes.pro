# RetroTunes - retro muziekspeler voor Sailfish OS (Commodore Callback 8020)

TARGET = harbour-retrotunes

CONFIG += sailfishapp c++11

# Versie komt uit rpm/harbour-retrotunes.spec (via %qmake5 VERSION=...)
isEmpty(VERSION): VERSION = 0.0.0
DEFINES += APP_VERSION=\\\"$$VERSION\\\"
QT += qml quick dbus network
PKGCONFIG += libresourceqt5

SOURCES += \
    src/main.cpp \
    src/tagreader.cpp \
    src/library.cpp \
    src/playlists.cpp \
    src/playqueue.cpp \
    src/coverprovider.cpp \
    src/radioaudio.cpp \
    src/radioinfo.cpp \
    src/castfinder.cpp \
    src/castserver.cpp \
    src/nestcast.cpp \
    src/alacwav.cpp \
    src/eventlog.cpp \
    src/coverfinder.cpp

HEADERS += \
    src/tagreader.h \
    src/library.h \
    src/playlists.h \
    src/playqueue.h \
    src/coverprovider.h \
    src/radioaudio.h \
    src/radioinfo.h \
    src/castfinder.h \
    src/castserver.h \
    src/nestcast.h \
    src/alacwav.h \
    src/eventlog.h \
    src/coverfinder.h

# Eigen map per versie: het startscherm onthoudt QML op bestandsnaam
outer.files = outer/*.qml
outer.path = /usr/share/$${TARGET}/outer/$${VERSION}
INSTALLS += outer

DISTFILES += \
    outer/*.qml \
    qml/harbour-retrotunes.qml \
    qml/cover/CoverPage.qml \
    qml/components/*.qml \
    qml/components/qmldir \
    qml/i18n/*.qml \
    qml/i18n/qmldir \
    qml/pages/*.qml \
    rpm/harbour-retrotunes.spec \
    harbour-retrotunes.desktop

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172
