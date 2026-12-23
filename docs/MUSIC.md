# Jukebox: music and internet radio (0.78)

Jukebox (`apps/jukebox`, creator `NfJb`) is Ninefold's music player: your MP3
and WAV files and playlists, internet radio, a search, and visuals that move with the
sound, in the window or across the whole screen. All of it is Ninefold's own
code. No Apple code is used, and its look is Ninefold's own platinum style.

![Jukebox](media/jukebox.png)

## Using it

- **Your music.** At start-up Jukebox looks through the `Music` folder on the
  card it is on, and its sub-folders, for `.mp3` and `.wav` files (or files
  of type `MPG3` or `WAVE`). The sample card has three short pieces of Ninefold's own there (see
  below). **File > Add to Library…** adds a file, and the rest of its folder,
  from anywhere. **File > Look for New Music** looks through `Music` again.
  Double-clicking a music file in the Finder opens it in Jukebox and plays it.
- **WAV files** (0.99) are those of plain samples (PCM): 8, 16, 24 or 32 bits,
  any number of channels up to eight (the first two are heard), up to 192 kHz
  (those over 48 kHz are brought down to it). Their `LIST INFO` tags are read.
  Compressed WAVs are not played. [Oompah](OOMPAH.md) makes them.
- **The library** lists Songs, Artists and Albums, from the files' ID3 tags
  (versions 1, 2.2, 2.3 and 2.4; a file without tags is named from its file
  name). Click a column heading to sort by it. Double-click an artist or an
  album to see its songs; Esc or ← goes back.
- **Search.** Just start typing (or click the search field): the list shows
  the songs whose name, artist, album or genre contain what you typed. Esc
  clears it.
- **Playlists.** **+** (or File > New Playlist, ⌘N) makes one. Drag songs onto
  it in the sidebar. Double-click a playlist's name to rename it. Delete (or
  Edit > Clear) takes the selected song out of a playlist; in the library it
  takes the song out of the library (the file stays on the card).
- **Playing.** Double-click a song, or select it and press Return. Space plays
  and pauses. The round buttons go back, play/pause and go forward (⌘[ and ⌘]
  also go back and forward). Click or drag in the progress bar to jump.
  **Shuffle** and **Repeat** (off, all, one) are at the bottom. Songs play
  gaplessly when the encoder recorded their padding (LAME's Xing/Info header),
  and seeking uses the file's table of contents when it has one.
- **Volume.** The slider, or ⌘U and ⌘D.

Jukebox keeps its library, playlists, stations and settings in a text file,
`Jukebox Library`, beside the program.

## Internet radio

- **My Stations** lists the stations you keep. **Radio > Add Station by
  Address…** (⌘L) takes a station's address: a stream (`http://host:port/…`),
  or a `.pls` or `.m3u` playlist that names one. Double-click a station to
  listen; **Radio > Remove Station** forgets it. A `.pls` or `.m3u` file opened
  from the Finder plays in Jukebox too.
- **Find Stations** (⌘K) searches the free community directory at
  radio-browser.info, by name or, with Radio > Search by Genre, by genre (a
  "tag" there: jazz, rock, ambient, news…). Type and press Return. It asks
  only for MP3 stations that stream without encryption, most listened-to
  first. **Radio > Add to My Stations** keeps the selected one.
- While a station plays, the display shows the song's title when the station
  sends one (Shoutcast/Icecast "ICY" metadata), and "Live" in place of a time.
  Pausing a station stops it, and Play connects again, so you hear it live
  rather than from where you paused.

What it can and can't do, plainly:

- Ninefold has no TLS yet, so Jukebox plays only `http://` stations, not
  `https://` ones. Many stations still offer plain HTTP streams, but a
  growing number don't. If the station directory itself only answers over
  https (its servers may redirect plain HTTP), Jukebox says so; you can still
  add stations by address.
- It plays MP3 streams only. A station that sends AAC or Ogg is named as such
  and not played.
- Redirects (up to five) and playlists that point to the stream are followed.
  A station that changes its sample rate mid-stream is followed too.
- Internet radio has been checked here against the protocol pieces (headers,
  ICY metadata at every chunk size, playlists, the directory's JSON), not
  against a live station: QEMU's Raspberry Pi model has no network card. On a
  real Pi 400 it uses the Ethernet or Wi-Fi that the Network control panel
  sets up.

## Visuals

The round button at the top right (or Visuals > Show Visuals, ⌘T) shows
pictures that move with the music in place of the list. **Visuals > Full
Screen** (⌘F), or double-clicking the pictures, fills the whole screen: the
menu bar and pointer hide, and the song's name shows for a few seconds when
it changes. Esc, Return, a click or ⌘F come back. In full screen ← and → change
the picture and Space plays and pauses.

![The spectrum, full screen](media/jukebox-spectrum.png)
![Swirl](media/jukebox-swirl.png)

| Visual | What it does |
|---|---|
| Spectrum | 48 bars from 40 Hz to 16 kHz on a log scale, with falling peak caps and a reflection; the colours drift |
| Oscilloscope | the waveform as two glowing traces that leave trails |
| Swirl | the wave bent into a ring, fed back into itself with a twist and a zoom, sparking on the beat |
| Plasma | a flowing colour field whose palette and speed follow the bass, middle and treble |
| Starfield | flying through stars that speed up with the music and flash on the beat |

They work from the samples being heard at that moment (a ring of the last
64 K samples sent to the sound hardware, read at the position the hardware
has reached), with a 1024-point fixed-point FFT, a Hann window, beat
detection (bass energy against its running average) and an automatic gain,
so quiet and loud recordings both fill the screen. Everything is integer
arithmetic: native programs don't use the FPU. They draw into a picture of at
most 640×400, which QuickDraw scales to the window or the screen.

## Inside

The bars above and below, with their buttons, are drawn smooth-edged in whole
numbers by `apps/jukebox/chrome.h` (0.994).

| Part | File | |
|---|---|---|
| MP3 decoder | `src/media/mp3.c`, `mp3.h`, `mp3tab.h` | MPEG-1, 2 and 2.5 Layer III, all rates and modes (joint stereo: M/S and intensity), fixed-point; tables made by `tools/mp3tables.py` from the formulas in the standard |
| Tags, stations, playlists, ICY | `apps/jukebox/meta.c` | portable C, no Toolbox |
| Visuals | `apps/jukebox/visuals.c` | portable C, no Toolbox |
| The program | `apps/jukebox/jukebox.c`, `resources.py` | Sound Manager double buffers, File Manager, nfnet TCP, Apple events |

Tests (`make test`):

- `tests/host/test_mp3.c` decodes files made by ffmpeg's LAME and Shine
  encoders at every sample rate, bit rate and channel mode
  (`tests/host/mk_mp3_tests.py`), and compares the result with ffmpeg's own
  decoder. It also checks the gapless lengths, and that damaged and truncated
  files are survived under AddressSanitizer.
- `tests/host/test_jukebox.c` checks ID3v1/v2.2/2.3/2.4 tags (with
  unsynchronisation, and thousands of damaged ones), the directory's JSON,
  `.pls`/`.m3u`, HTTP and ICY headers, ICY metadata split at every chunk size
  from 1 to 64 bytes, and every visual at several sizes: the spectrum finds a
  1 kHz tone in the right band, beats are seen, and silence stays dark.

New system calls for it (`docs/NATIVE.md`): `NFGetIndItem`, `NFPathToSpec`,
`NFSpecToPath` and `FSpDirCreate` for walking folders; `HideMenuBar`,
`ShowMenuBar` and `IsMenuBarVisible` for full screen (while the bar is hidden,
windows may cover its strip, as on Mac OS). QuickDraw's `CopyBits` gained a
fast path for scaling 32-bit pictures.

## The sample music

`art/music` holds three short pieces written for Ninefold, made from nothing
but sine waves, noise and envelopes by `tools/ninefoldmusic.py` and encoded
with LAME at 128 kbit/s: "Platinum Morning" (an easy electric-piano groove),
"Startup Chime Waltz" (bells and an organ in 3/4) and "Night Drive Arcade" (a
square-wave chase), by "The Ninefold Band", album "Ninefold Sampler". They are
as free as the rest of Ninefold.
