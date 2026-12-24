# RetroTunes

A retro music player for the Commodore Callback 8020. Spinning cassette, chunky pixel covers, and C64, amber, green phosphor and LCD themes. Made for real buttons. Runs on Sailfish OS.

Retro muziekspeler voor Sailfish OS, gemaakt voor de **Commodore Callback 8020**
(klaptelefoon, scherm 480 × 640, T9-toetsenbord). Werkt ook met aanraken.

## Wat kan het?

- **Formaten:** MP3, FLAC, M4A/AAC, Ogg Vorbis, Opus, WAV (afspelen via GStreamer van het systeem).
- **Bibliotheek** zoals op de iPod: Artiesten → Albums → Nummers, Albums, Nummers, Genres.
  Zoekt muziek in *Muziek*, *Downloads* en op de **geheugenkaart**.
  Bij *Instellingen → Muziekmappen* voeg je zelf mappen toe of haal je ze weg.
  Verwijderen haalt een map alleen uit de app; de bestanden blijven staan.
- **Mappen:** blader door de opslag en speel een hele map af, of zet die in een playlist.
- **Playlists:** maken, hernoemen, verwijderen, nummers toevoegen/verwijderen/verplaatsen.
  Je kunt een heel album, een artiest of een map in één keer toevoegen.
  Ze worden opgeslagen als `.m3u8` in `Muziek/Playlists`, dus je kunt ze ook op je computer maken of bewerken.
- **Slimme lijsten:** Recent toegevoegd, Meest afgespeeld, Recent afgespeeld.
- **Afspelen:** shuffle, herhalen (alles / één nummer), *Speel hierna*, *Zet in wachtrij*, wachtrij bekijken.
  De app onthoudt waar je was, ook na opnieuw opstarten.
- **Zoeken** op titel, artiest of album.
- **Slaaptimer** (15/30/60/90 min).
- **Buitenscherm van de 8020:** toont tijdens het afspelen de albumhoes, titel en artiest; daarna weer het gewone scherm.
  Uitzetten kan bij *Instellingen → Buitenscherm*.
- **Twee talen:** Nederlands en Engels. De app volgt de taal van de telefoon (Engels als die niet Nederlands is);
  wisselen kan bij *Instellingen → Taal / Language*.
- **Eigen hoofdmenu:** zet onderdelen als *Genres* uit bij *Instellingen → Hoofdmenu*. Instellingen blijft altijd staan.
- **Retro-uiterlijk:** vier kleurenschema's (Commodore 64, amber monitor, groene fosfor, LCD),
  scanlines, en albumhoezen als gepixelde, geditherde afbeelding in de themakleur (uit te zetten).
- Albumhoezen uit de tags (MP3/FLAC/M4A/Ogg) of uit `cover.jpg`/`folder.jpg` in de map.
- Bediening vanaf het vergrendelscherm/koptelefoon via MPRIS (als het systeem dat ondersteunt).

## Toetsen

| Toets | In lijsten | Op *Nu speelt* |
|---|---|---|
| ▲ ▼ (of 2 / 8) | omhoog / omlaag | 10 s vooruit / terug |
| OK | openen / afspelen | afspelen / pauze |
| OK lang ingedrukt, Menu of F1 | opties (playlist, wachtrij, …) | opties |
| ▶ rechts | openen | volgend nummer |
| ◀ links, Terug, C | terug | vorig nummer (Terug = terug) |
| 7 / 9 | pagina omhoog / omlaag | |
| 5 | afspelen / pauze | afspelen / pauze |
| 4 / 6 | vorig / volgend nummer | vorig / volgend nummer |
| 1 / 3 | 10 s terug / vooruit | 10 s terug / vooruit |
| \* | shuffle aan/uit | shuffle aan/uit |
| # | herhalen: uit → alles → één | idem |
| 0 of F2 | naar *Nu speelt* | |

Een playlist maken: *Playlists → + Nieuwe playlist*, of houd **OK** ingedrukt op een nummer, album,
artiest of map en kies **Voeg toe aan playlist**.

## Bouwen

Je hebt de **Sailfish SDK** nodig: <https://docs.sailfishos.org/Tools/Sailfish_SDK/>.
Op een Mac gebruikt die Docker of VirtualBox voor de build-engine.

1. Kijk eerst op de telefoon welke versie en architectuur hij heeft:
   *Instellingen → Over dit apparaat*, of in de terminal `uname -m`
   (`aarch64` = 64-bit, `armv7l` = 32-bit; de Helio G81 is vrijwel zeker `aarch64`).
2. Met de SDK-IDE: open `harbour-retrotunes.pro`, kies de kit
   `SailfishOS-<versie>-aarch64`, en kies *Build → Deploy* (als RPM).
3. Of op de commandoregel, in deze map:

   ```bash
   sfdk config target=SailfishOS-5.0.0.62-aarch64
   ```

   ```bash
   sfdk build
   ```

   Het pakket komt in `RPMS/harbour-retrotunes-1.4.0-1.aarch64.rpm`.
   (Pas het versienummer van het target aan naar wat `sfdk tools list` toont.)

## Installeren op de telefoon

1. Zet op de telefoon *Instellingen → Onbetrouwbare software* (Untrusted software) aan,
   of zet de ontwikkelaarsmodus aan.
2. Kopieer het `.rpm`-bestand naar de telefoon (USB of geheugenkaart) en tik erop in de bestandsbeheerder.
   Of via de terminal/SSH:

   ```bash
   devel-su pkcon install-local harbour-retrotunes-1.4.0-1.aarch64.rpm
   ```

## Testen in de emulator als Commodore 8020

In de Sailfish SDK staat een eigen toestelmodel **Commodore Callback 8020** (scherm 480 × 640).
Zet de emulator erop met:

```bash
sfdk emulator set SailfishOS-5.1.0.11 device-model="Commodore Callback 8020" downscale=no
```

**Als één telefoon:** dubbelklik op `tools/8020-emulator.cmd`. Dat opent de opengeklapte 8020 met het
emulatorscherm ingebouwd in de bovenste helft (aanraakbaar met de muis) en het toetsenbord eronder.
Draait de emulator nog niet, dan wordt hij gestart. Het display staat op **ware grootte** (3,25", 49,5 × 66 mm) en de telefoon is in dezelfde verhouding geschaald (ca. 64 × 221 mm; echt: 61 × 228 mm, de tekening van Commodore is iets gedrongener); de echte afmetingen van je beeldscherm worden uit de monitorgegevens (EDID) gehaald. Bij de eerste keer vraagt VirtualBox of hij naar de
schaalbare modus mag: kies *Switchen* (en vink "niet opnieuw tonen" aan).

Je kunt ook je eigen pc-toetsenbord gebruiken terwijl het telefoonvenster actief is: pijltjes, Enter (OK),
Esc/Backspace (terug), F1, F2 (C=), F3, 0–9, \* en #. Het automatisch "vangen" van het toetsenbord door
VirtualBox staat uit (`VBoxManage setextradata global GUI/Input/AutoCapture false`), zodat je toetsenbord
in andere programma's gewoon blijft werken.

Alleen het toetsenbord als los venster: dubbelklik op `tools/8020-toetsenbord.cmd`. Dat opent een venster met het toetsenbord
van de 8020, ingedeeld zoals op de technische tekening op commodore.net: softkeys, navigatiekruis met OK,
groene en rode toets, F1 / C= / F3 en de T9-toetsen. Elke knop stuurt een toets naar de emulator
(OK ingedrukt houden werkt ook). Welke toetscodes de echte 8020 stuurt is nog niet bekend; in het venster:

| Knop | Stuurt | In RetroTunes |
|---|---|---|
| linker softkey | Menu | opties |
| rechter softkey, rode toets | Esc | terug |
| groene toets | 5 | afspelen / pauze |
| F1 | F1 | opties |
| C= | F2 | naar *Nu speelt* |
| F3 | F3 | (nog niets) |

## Projectindeling

```
src/tagreader.*      tags en duur lezen (MP3/FLAC/M4A/Ogg/Opus), zonder externe bibliotheken
src/library.*        muziek zoeken en indexeren (met cache), artiesten/albums/genres, statistieken
src/playlists.*      .m3u8-playlists in Muziek/Playlists
src/playqueue.*      wachtrij, shuffle, herhalen, onthouden waar je was
src/coverprovider.*  albumhoezen (+ retro-dithering)
qml/components/      thema (Retro), speler (Player), lijst, pagina-basis
qml/pages/           schermen: hoofdmenu, bladeren, Nu speelt, opties, instellingen
tests/               test voor de tag-lezer (draait op elke computer met een C++-compiler)
```

De tag-lezer-test draaien (op Mac/Linux):

```bash
python3 tests/make_samples.py /tmp/rt-samples && c++ -std=c++11 tests/test_tags.cpp src/tagreader.cpp -o /tmp/rt-test && /tmp/rt-test /tmp/rt-samples
```
