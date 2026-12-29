# RetroTunes

A retro music player for the Commodore Callback 8020. Spinning cassette, chunky pixel covers, and C64, amber, green phosphor and LCD themes. Made for real buttons. Runs on Sailfish OS.

RetroTunes is designed for the 8020's 480 × 640 screen and T9 keypad. It also works with touch.

## Features

- **Formats:** MP3, FLAC, M4A/AAC, Ogg Vorbis, Opus and WAV (played through the system's GStreamer).
- **Library** like on an iPod: Artists → Albums → Songs, plus Albums, Songs and Genres.
  It looks for music in *Music*, *Downloads* and on the **memory card**.
  Add or remove folders yourself in *Settings → Music folders*.
  Removing a folder only takes it out of the app; your files stay where they are.
- **Albums as a list or a grid** of three covers side by side (press ▲ on the first album, then ◀ ▶, or tap *List* / *Grid*).
- **Folders:** browse the storage and play a whole folder, or add it to a playlist.
- **Playlists:** create, rename and delete them, and add, remove or move songs.
  You can add a whole album, artist or folder at once.
  They are saved as `.m3u8` files in `Music/Playlists`, so you can also make or edit them on your computer.
- **Smart lists:** Recently added, Most played and Recently played.
- **Playback:** shuffle, repeat (all / one song), *Play next*, *Add to queue* and a queue view.
  The app remembers where you were, even after a restart.
- **FM radio of the 8020:** tune by hand or let it search, and save your stations.
  Keys 1–9 pick a station; hold one to save the current station there. Station names come from the broadcast (RDS), or type your own.
  When a station sends it, you also see what is playing now and what kind of programme it is. Stereo needs headphones or a stereo speaker, and good reception.
- **Play on a Google Nest** or other Cast speaker on the same Wi-Fi: press **9** on *Now playing* (or tap the name of the device), or use *Settings → Play on*.
  Apple Lossless works too: a speaker does not know that format, so the app unpacks it to WAV on the fly.
  The speaker fetches the song straight from your phone, so nothing goes through the internet.
  Keep the app open; the phone may be closed. Music only, not the FM radio.
- **Search** by title, artist or album.
- **Log** (*Settings → Log*): shows why the music stopped. It stays on the phone and holds no song titles.
- **Sleep timer** (15/30/60/90 min).
- **Outer display of the 8020:** shows the album cover, title and artist while music is playing, then returns to the normal screen.
  You can turn this off in *Settings → Outer display*.
- **Two languages:** Dutch and English. The app follows the phone's language (English if it isn't Dutch);
  switch in *Settings → Taal / Language*.
- **Your own main menu:** hide items such as *Genres* in *Settings → Main menu*. Settings itself always stays visible.
- **Retro looks:** four colour themes (Commodore 64, amber monitor, green phosphor, LCD),
  scanlines, and album covers as pixelated, dithered images in the theme colour (can be turned off).
- Album covers from the tags (MP3/FLAC/M4A/Ogg) or from `cover.jpg`/`folder.jpg` in the folder.
- **Find missing covers:** *Settings → Find covers* looks up albums without a cover on [MusicBrainz](https://musicbrainz.org)
  and gets the picture from the [Cover Art Archive](https://coverartarchive.org). Or hold **OK** on one album.
  This only happens when you ask for it, and sends just the artist and album title. Your music files are not changed.
- Control from the lock screen or headphones through MPRIS (if the system supports it).

## Keys

| Key | In lists | On *Now playing* |
|---|---|---|
| ▲ ▼ (or 2 / 8) | up / down | 10 s forward / back (on a Nest: its volume) |
| OK | open / play | play / pause |
| Hold OK, Menu or F1 | options (playlist, queue, …) | options |
| ▶ right | open | next song |
| ◀ left, Back, C | back | previous song (Back = back) |
| 7 / 9 | page up / down | 9 = choose the device |
| 5 | play / pause | play / pause |
| 4 / 6 | previous / next song | previous / next song |
| 1 / 3 | 10 s back / forward | 10 s back / forward |
| \* | shuffle on/off | shuffle on/off |
| # | repeat: off → all → one | same |
| 0 or F2 | go to *Now playing* | |

On the *FM radio* screen:

| Key | Does |
|---|---|
| OK | radio on / off |
| ◀ ▶ | 0.1 MHz down / up; hold = search for the next station |
| ▲ ▼ | previous / next saved station |
| 1–9 | pick a saved station; hold = save the current station there |
| \* | save under the first free number |
| # | search the whole band |
| Hold OK, Menu or F1 | options (rename, remove, loudspeaker, sleep timer) |

After using the radio, 5 and 4 / 6 in the lists (and the headphone buttons) control the radio until you play music again.

To make a playlist, choose *Playlists → + New playlist*, or hold **OK** on a song, album,
artist or folder and choose **Add to playlist**.

## Building

You need the **Sailfish SDK**: <https://docs.sailfishos.org/Tools/Sailfish_SDK/>.
On a Mac it uses Docker or VirtualBox for the build engine.

1. First check which version and architecture the phone has:
   *Settings → About product*, or run `uname -m` in the terminal
   (`aarch64` = 64-bit, `armv7l` = 32-bit; the 8020 uses `aarch64`).
2. With the SDK IDE: open `harbour-retrotunes.pro`, select the kit
   `SailfishOS-<version>-aarch64`, and choose *Build → Deploy* (as RPM).
3. Or on the command line, in this folder:

   ```bash
   sfdk config target=SailfishOS-5.1.0.11-aarch64
   ```

   ```bash
   sfdk build
   ```

   The package ends up in `RPMS/harbour-retrotunes-1.5.0-1.aarch64.rpm`.
   In the releases this file is called `RetroTunes1.5.0.rpm`.
   (Change the target's version number to one that `sfdk tools list` shows.)

## Installing on the phone

Download the latest `.rpm` from [Releases](https://github.com/booth0189/Callback-RetroTunes/releases/latest).

1. On the phone, turn on *Settings → Untrusted software*, or enable developer mode.
2. Copy the `.rpm` file to the phone (USB or memory card) and tap it in the file manager.
   Or use the terminal/SSH:

   ```bash
   devel-su pkcon install-local RetroTunes1.5.0.rpm
   ```

3. Open the app once, so it can set up the outer display.

## Testing in the emulator as a Commodore 8020

These tools are for Windows. They need a device model called **Commodore Callback 8020** (480 × 640 screen)
in the Sailfish SDK. If your SDK doesn't have it, add it yourself first. Then apply it to the emulator:

```bash
sfdk emulator set SailfishOS-5.1.0.11 device-model="Commodore Callback 8020" downscale=no
```

**As one phone:** double-click `tools/8020-emulator.cmd`. This opens the unfolded 8020 with the
emulator screen built into the top half (you can tap it with the mouse) and the keypad below it.
It starts the emulator if it isn't running yet. The picture of the phone, `tools/8020-voorkant.png`,
is not included in this repository because it was cut from Commodore's technical drawing.

The display is shown at **actual size** (3.25", 49.5 × 66 mm), based on the monitor's own size data (EDID).
The phone is scaled by the same factor (about 64 × 221 mm; the real one is 61 × 228 mm, because
Commodore's drawing is slightly stockier). The first time, VirtualBox asks whether it may switch to
scaled mode: choose *Switch* and tick the box to not show the message again.

You can also use your PC keyboard while the phone window is active: arrow keys, Enter (OK),
Esc/Backspace (back), F1, F2 (C=), F3, 0–9, \* and #. To keep VirtualBox from capturing your keyboard
while you work in other programs, turn off auto-capture:
`VBoxManage setextradata global GUI/Input/AutoCapture false`.

**Keypad only:** double-click `tools/8020-toetsenbord.cmd`. This opens a window with the 8020's keypad,
laid out like the technical drawing on commodore.net: softkeys, navigation pad with OK,
green and red keys, F1 / C= / F3 and the T9 keys. Each button sends a key to the emulator
(holding OK works too). Not all key codes of the real 8020 are known yet; in this window:

| Button | Sends | In RetroTunes |
|---|---|---|
| left softkey | Menu | options |
| right softkey, red key | Esc | back |
| green key | 5 | play / pause |
| F1 | F1 | options |
| C= | F2 | go to *Now playing* |
| F3 | F3 | (nothing yet) |

## Project layout

```
src/tagreader.*      reads tags and duration (MP3/FLAC/M4A/Ogg/Opus) without external libraries
src/library.*        finds and indexes music (with cache), artists/albums/genres, statistics
src/playlists.*      .m3u8 playlists in Music/Playlists
src/playqueue.*      queue, shuffle, repeat, remembers where you were
src/coverprovider.*  album covers (+ retro dithering)
src/radioaudio.*     sound of the FM radio
src/radioinfo.*      station text (RDS) and stereo, read from the radio chip
src/castfinder.*     finds Cast speakers on the Wi-Fi (mDNS)
src/nestcast.*       controls the speaker (Google Cast)
src/castserver.*     small web server the speaker gets the song from
src/alacwav.*        reads Apple Lossless as if it were WAV
src/eventlog.*       why did the music stop (Settings → Log)
qml/components/      theme (Retro), player (Player), list, base page
qml/i18n/            Dutch and English texts
qml/pages/           screens: main menu, browsing, Now playing, options, settings
outer/               the 8020's outer display
tests/               test for the tag reader (runs on any computer with a C++ compiler)
tools/               8020 phone window and keypad for the emulator (Windows)
```

To run the tag reader test (on Mac/Linux):

```bash
python3 tests/make_samples.py /tmp/rt-samples && c++ -std=c++11 tests/test_tags.cpp src/tagreader.cpp -o /tmp/rt-test && /tmp/rt-test /tmp/rt-samples
```

## License

[MIT](LICENSE) © 2026 booth0189
