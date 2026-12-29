# Geen naam van de bouwcomputer in het pakket
%global _buildhost retrotunes

Name:       harbour-retrotunes
Summary:    Retro music player for the Commodore Callback 8020
Version:    1.5.0
Release:    1
License:    MIT
URL:        https://github.com/booth0189/Callback-RetroTunes
Source0:    %{name}-%{version}.tar.bz2

Requires:   sailfishsilica-qt5 >= 0.10.9
Requires:   qt5-qtdeclarative-import-multimedia
Requires:   qt5-qtmultimedia-plugin-mediaservice-gstmediaplayer
Requires:   nemo-qml-plugin-configuration-qt5

BuildRequires:  pkgconfig(sailfishapp) >= 1.0.2
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  pkgconfig(Qt5DBus)
BuildRequires:  pkgconfig(Qt5Network)
BuildRequires:  pkgconfig(libresourceqt5)
BuildRequires:  desktop-file-utils

%description
RetroTunes is a retro music player for Sailfish OS. It plays MP3, FLAC,
M4A/AAC, Ogg Vorbis, Opus and WAV, with a library, playlists, shuffle and
repeat. It also plays the FM radio of the 8020 and saves your stations.
Music can also play on a Google Nest or other Cast speaker.
It can be controlled entirely with the keys.

%prep
%setup -q -n %{name}-%{version}

%build
%qmake5 VERSION=%{version}
%make_build

%install
%qmake5_install

# CallRack leest hier de geinstalleerde versie; gaat vanzelf mee met Version
desktop-file-install --delete-original \
  --set-key=X-CallRack-Version --set-value=%{version} \
  --dir %{buildroot}%{_datadir}/applications \
   %{buildroot}%{_datadir}/applications/*.desktop

# Buitenscherm van de 8020: na een update naar de map van deze versie wijzen
%post
u=$(getent passwd 100000 | cut -d: -f1)
[ -n "$u" ] && su -s /bin/sh "$u" -c '
  export DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/100000/dbus/user_bus_socket
  case "$(dconf read /desktop/lipstick-jolla-home/aux_display_view 2>/dev/null)" in
    *"/harbour-retrotunes/"*)
      dconf write /desktop/lipstick-jolla-home/aux_display_view "\"%{_datadir}/%{name}/outer/%{version}/OuterDisplay.qml\"" ;;
  esac' || :

# Bij verwijderen (niet bij een update) het vorige buitenscherm terugzetten
%preun
if [ "$1" -eq 0 ]; then
  u=$(getent passwd 100000 | cut -d: -f1)
  [ -n "$u" ] && su -s /bin/sh "$u" -c '
    export DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/100000/dbus/user_bus_socket
    case "$(dconf read /desktop/lipstick-jolla-home/aux_display_view 2>/dev/null)" in
      *"/harbour-retrotunes/"*)
        prev=$(dconf read /apps/harbour-retrotunes/outerPrevious 2>/dev/null)
        case "$prev" in
          *"/"*) dconf write /desktop/lipstick-jolla-home/aux_display_view "$prev" ;;
          *) dconf reset /desktop/lipstick-jolla-home/aux_display_view ;;
        esac ;;
    esac' || :
fi

%files
%defattr(-,root,root,-)
%license LICENSE
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png
