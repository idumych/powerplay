# PowerPlay

![PowerPlay: Play it back, SoundPlay style. Screenshots of the Library window, SomaFM stations in Tracker, the Radio menu, the What's new tour and the controller playing a station, on Haiku](docs/hero.png)

**An audio player and Internet radio for [Haiku](https://www.haiku-os.org)
and [Renku OS](https://github.com/RenkuOS), Linux through
[Hokku](https://github.com/idumych/hokku), and
[VitruvianOS](https://v-os.dev), a BeOS-like OS based on Linux.**

An audio player in the spirit of SoundPlay: a compact controller with
variable-speed and backwards playback, a playlist, a 10-band equalizer, and
a small analog VU meter that can sit in the Deskbar (or the desktop's tray on
Linux). It can instead show a Library window, a music library in columns, or
wear classic Winamp 2.x skins, with their equalizer and playlist windows.

It also plays Internet radio, and keeps it the BeOS way: a station is a
file with attributes, the Radio menu is a query, and every song heard is a
file a query can find.

> **[Download PowerPlay 0.3.0](https://github.com/idumych/powerplay/releases/tag/v0.3.0)**
> for Haiku R1/beta6 and Renku OS (`pkgman install ./powerplay-0.3.0-1-x86_64.hpkg`,
> or `-arm64` on Renku OS arm64), Linux (`chmod +x PowerPlay-0.3.0-x86_64.AppImage`,
> or `-aarch64`) and VitruvianOS (`sudo apt install ./powerplay_0.3.0-1_amd64.deb`,
> or `_arm64`). New in 0.3.0: Internet radio, stations as files, and a tour of
> them. See [Status](#status).

PowerPlay is a new program inspired by SoundPlay, the BeOS player by Marco
Nelissen. It shares no code, images or text with it, and is **not affiliated
with or endorsed by** its author; the controller's and meter's look was
measured from screenshots. It follows the Haiku Human Interface Guidelines.

## Screenshots

![PowerPlay on Haiku R1/beta6, with its meter in the Deskbar](docs/screenshots/haiku-powerplay.png)

PowerPlay on Haiku R1/beta6: the controller (speed slider from -400% to
+400%, position bar, volume knob) and the equalizer, with the VU meter in the
Deskbar.

![PowerPlay's controller, playlist and equalizer on Linux](docs/screenshots/linux-powerplay.png)

The same on Linux, with the playlist.

![PowerPlay's Library window on Haiku](docs/screenshots/haiku-library.png)

The Library window (Skins ▸ Library window): the songs PowerPlay knows, with
their titles, artists and albums read from their tags, a search field, and
the playlist as a second source. It's made of Haiku's own controls, so it
takes on the system's look, here with the
[Gonx](https://github.com/idumych/gonx) decorator and control look:

![The Library window with the Gonx look](docs/screenshots/haiku-library-gonx.png)

### Radio

Taken on Haiku R1/beta6 in a VM, except the last one, on Linux.

| ![SomaFM's channels as station files in Tracker](docs/screenshots/haiku-somafm-stations.png) | ![The Radio menu, with a submenu per genre](docs/screenshots/haiku-radio-menu.png) |
|---|---|
| **Stations are files**: SomaFM's channels in Tracker, with their genres as a column | **The Radio menu**: recently played, then a submenu per genre, built from a query |
| ![The controller playing a station, with the song's title](docs/screenshots/haiku-station-playing.png) | ![The song's title beside the meter in the Deskbar](docs/screenshots/haiku-deskbar-ticker.png) ![The title as a tooltip on a vertical Deskbar](docs/screenshots/haiku-deskbar-tooltip.png) |
| **Playing a station**: the song's title, from the station | **The title in the Deskbar**: scrolling beside the needles, or as a tooltip on a vertical Deskbar |
| ![The What's new tour](docs/screenshots/haiku-tour.png) | ![The What's new tour on Linux](docs/screenshots/linux-tour.png) |
| **What's new**: a short tour at first launch | **The same on Linux** |

### Winamp skins

<img src="docs/screenshots/skin-power-station.png" alt="The Power Station skin" align="left" hspace="8">

**Power Station**, PowerPlay's own skin (Skins ▸ Power Station): a
brushed-steel panel with amber displays, status lamps, push buttons, LED
faders and a lightning-bolt badge, with matching equalizer and playlist
windows. It's drawn by `tools/make-skin.py` and built into the app.

<br clear="left">

Any classic Winamp 2.x skin works too. These are third-party skins from the
Winamp skin archives, shown here running in PowerPlay; they are their
authors' work and don't come with PowerPlay.

| MountainDew by DrewskiZ | MarioAmp by TheMole | ThePeoplesAmp (author unknown) | Make Me Sad by Valerie |
|---|---|---|---|
| ![MountainDew](docs/screenshots/skin-mountaindew.png) | ![MarioAmp](docs/screenshots/skin-marioamp.png) | ![ThePeoplesAmp](docs/screenshots/skin-thepeoplesamp.png) | ![Make Me Sad](docs/screenshots/skin-makemesad.png) |

## Features

**Playing**

- Plays what the Media Kit can decode (on Haiku MP3, WAV, FLAC, Ogg…;
  on Linux MP3, WAV, FLAC and Ogg Vorbis), at any speed
  from -400% to +400%: backwards too, smoothly, with cubic interpolation.
- Playlist: add files or drop them, sort, shuffle, repeat; it's remembered
  with the place in the song.
- Equalizer: ten bands (60 Hz to 16 kHz) and a preamp, with Winamp's presets.
- Library window: every song added, in sortable columns (song, time, artist,
  album) read from ID3, FLAC and Ogg tags, with search; double-click a song
  to play the list from there.
- VU meter in the window, in the Deskbar on Haiku (click it for play
  controls), and on Linux in Hokku's Deskbar or as two tray icons, one per
  needle. "Lively needles" (on by default) follow the beat; turned off
  they're a classic VU (300 ms, 0 VU = -18 dBFS RMS). It can also show the
  song's title.
- Winamp 2.x skins: main window, equalizer and playlist; double size; skins
  without an equalizer or playlist borrow Power Station's.

**Radio**

- Internet radio and remote files: Radio ▸ Open URL…, links in `.m3u` and
  `.pls` playlists, URLs on the command line, and links dragged from a web
  browser.
- A live stream shows the song playing, as the station sends it. Remote
  files are downloaded first, then play like local ones, with seeking and
  reverse.
- Stations are files, with their URL, genre and bit rate as attributes and
  the song playing now on the file, shown as columns in Tracker. Web
  bookmark files play too.
- The Radio menu is built from a query for station files: recently played,
  then a submenu per genre.
- Save as station, or drag the title from the window to the Desktop or a
  Tracker window, to make a station file.
- Get SomaFM channels makes a station file for each of SomaFM's channels,
  sorted by genre.
- Every song heard is logged as a file (artist, title, station, time), so a
  query finds what played yesterday.
- Record stream saves what a station plays, a file per song, tagged with its
  artist and title.

**Other**

- Scripting with `hey` (below): what's playing, the meter's levels, playing
  a URL.
- A short tour of what's new at first launch (File ▸ What's new…).

## Looks and skins

PowerPlay opens in its own window; File ▸ Playlist (Command+L) and File ▸
Equalizer (Command+E) open its playlist and equalizer. From the Skins menu
it can instead show the Library window, or look like a Winamp 2.x player, in
Power Station or any other skin; "PowerPlay window" goes back.

The Library window is made of Haiku's own controls. Its Library lists every
song added to PowerPlay (File ▸ Add to library, the + button, or files
dropped on it; whatever is played joins it too), and Playlist the songs
playing now. Click a column's title to sort by it; type in Search to narrow
the list to songs whose title, artist or album match. Double-clicking a song
in the Library (or pressing Enter) makes the songs listed the playlist and
plays from that one; Delete removes the selected songs from the list
showing. Space plays and pauses, and the display's bar can be dragged to go
elsewhere in the song.

To add skins, put `.wsz` files (or folders of unpacked ones) in
`~/config/settings/PowerPlay/Skins` (`~/.config/cosmoe/PowerPlay/Skins` on
Linux), or drop a `.wsz` on the player to copy it there, then choose it from
the Skins menu. Right-click a skin for the menu. Its EQ and PL buttons open
the skin's equalizer (with Winamp's presets) and playlist (drag its corner to
resize it; ADD, REM, SEL, MISC and LIST open menus; double-click an entry to
play it, Delete removes the selection). The clutter bar's D (or Command+D,
or Double size in the menu) draws the skin at twice its size. The keys are
Winamp's: z previous, x play, c pause, v stop, b next. Shaped skins
(region.txt) are drawn square.

## Radio

Radio ▸ Open URL… (Command+U) plays a stream or a remote file from its URL,
as do `PowerPlay https://…` on the command line, a link dragged from a web
browser, and `http://` and `https://` lines in `.m3u` and `.pls` playlists.

A live stream shows the song the station says is playing. There is no
seeking or reverse while it's live; Pause disconnects and Play connects
again. A remote file (one with a length) is downloaded first, then plays
like a local one, with seeking and reverse.

**Stations.** Radio ▸ Save as station saves the station playing as a file
in `~/config/settings/PowerPlay/Stations`; dragging the title at the top of
the window to the Desktop or a Tracker window makes one there. A station
file (type `application/x-vnd.PowerPlay-station`) keeps its URL in
`META:url`, its genre in `Media:Genre` and its bit rate in `Audio:Bitrate`;
while it plays, `Audio:Artist` and `Media:Title` follow the song, and "Last
played" is set. Tracker shows these as columns, and edits them. Station
files can live anywhere: the Radio menu queries for them each time it
opens, with the ten played last under Recently played, then a submenu per
genre. Radio ▸ Show stations opens the stations folder. Double-clicking a
station plays it, and a Web bookmark file dropped on PowerPlay plays too.

Radio ▸ Get SomaFM channels makes a station file for each of
[SomaFM](https://somafm.com)'s channels, in a SomaFM folder among the
stations; fetching again brings them up to date.

**Songs heard.** Every song a station plays is logged as a file in
`~/config/settings/PowerPlay/Heard`, with its artist, title, station and the
time it was heard as attributes, so a query finds them. The last 1000 are
kept.

**Recording.** Radio ▸ Record stream, while a station plays, saves it to
`~/Radio recordings`, a file per song named after it, with its artist and
title as attributes.

**In the Deskbar.** Settings ▸ Show song title in Deskbar scrolls the
song's title beside the meter's needles; on a Deskbar down the side of the
screen there's no room, so the title shows as a tooltip on the meter
instead.

On Linux the settings folders are under `~/.config/cosmoe/PowerPlay`
instead of `~/config/settings/PowerPlay`.

## Status

| Part | State |
|---|---|
| Playback, playlist, equalizer, VU meter, Library, Winamp skins | Tested in 0.3.0 on every platform below (release notes, "Tested") |
| Internet radio with station titles, stations, Radio menu, SomaFM channels, scripting | Tested in 0.3.0 on Haiku R1/beta6 x86_64, Renku OS arm64 (emulated) and Linux x86_64 |
| Songs heard, recording, Deskbar title, dragging stations in and out, the tour | Tried on Haiku R1/beta6 x86_64 and Linux x86_64 while they were made; not part of the release checks |

**Known limits.**
- **VitruvianOS:** radio plays through V\OS's own Media Kit, without station titles, and Record stream and Get SomaFM channels aren't there. Its file system has no queries yet, so the Radio menu lists the stations folder's stations only.
- **IPv6:** a station whose name resolves to an IPv6 address first can't be reached on a network without IPv6. The system's HTTP code tries only the first address.
- **Remote files:** these are fetched whole before they play, and refused above 500 MB.
- **Skins:** shaped Winamp skins (region.txt) are drawn square.

## Platforms

| Platform | Package | State |
|---|---|---|
| Haiku R1/beta6 x86_64 (also Renku OS) | `.hpkg` | 0.3.0 tested |
| Renku OS arm64 | `.hpkg` | 0.3.0 tested on Renku's arm64 nightly in emulated QEMU |
| Linux x86_64 and aarch64 (glibc 2.39+) | AppImage, built with [Hokku](https://github.com/idumych/hokku) | 0.3.0 tested on x86_64; aarch64 started under X11 and Wayland in CI |
| VitruvianOS amd64 and arm64 | `.deb` | 0.3.0 tested on VitruvianOS 0.7.0 (arm64 in emulated QEMU) |

All packages are built in GitHub Actions: the x86_64 `.hpkg` in a Haiku R1/beta6 VM, the
arm64 one cross-built against Renku OS's arm64 packages.

## Building

On Haiku: `make`, then `./PowerPlay [file]`. On Linux, against an installed
Hokku: `make COSMOE_ROOT=/usr/local`. Host tests on any system: `make test`.

## Scripting

`hey PowerPlay get Levels` returns the needles' deflection
(`left=0.3981 right=0.3981 playing=1` for a -20 dBFS sine; 0.708 is 0 VU, which is
-18 dBFS RMS, and 1.0 the right end of the scale, +3 VU). `hey PowerPlay get
Status` gives the playlist entry, speed, position and length.

`hey PowerPlay get Title` returns what's playing: a station's
"Artist - Title", or the file's name. `hey PowerPlay get URL` returns the
stream playing, and `hey PowerPlay set URL to https://…` plays one.

## Licence

MIT. The sample skins shown above belong to their authors.
