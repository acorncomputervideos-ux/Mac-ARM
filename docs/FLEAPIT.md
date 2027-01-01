# The Fleapit

A scruffy little cinema for films on a USB stick, or on the card
(`apps/fleapit`, original code; Ninefold 2.2).

## Using it

Put a stick in and open the Fleapit. Every film on it is on **Tonight's
Programme**, with those on the computer itself. Click one: the lights go
down and the curtains open. Or double-click a film in any folder.

* **Space** stops and starts it. The **left and right arrows** go ten
  seconds back and on, **up and down** are the loudness, **F** (or
  Command-F) is the full screen, **S** the subtitles, and **Escape**
  leaves the full screen, then the film.
* Move the mouse for the controls; they go away by themselves. Edwin sits
  on them.
* Leave a film half way and it keeps the place. The programme shows a
  picture of where you were, and how much there is to go.
* **Subtitles**: a `.srt` file with the same name, beside the film.
* The screen saver and sleep wait until it's over.

## What it can show

| | |
| --- | --- |
| Files | MP4, M4V, MOV and MKV, over 4 GB too where the disk allows it |
| Pictures | H.264: Baseline, Main and High, 8 bits, 4:2:0, which is what nearly all phones, cameras and films for sale without locks have used; turned the right way up for a phone held upright |
| Sound | AAC (LC), one channel to six, mixed to two |

Not: H.265 (newer phones have a setting, "Most Compatible", to record
H.264), interlaced television, AV1, VP9, DVDs, or anything with a lock on
it. A film with another kind of sound plays without it, and says so.

A Pi 400 has circuits of its own for H.264. The Fleapit doesn't use them:
it works every picture out on the processor, so how large a film plays
smoothly depends on the film. 720p ought to be comfortable; that, and 1080p,
have been tried in the emulator but not timed on a real Pi 400. When it
can't keep up, the sound goes on and pictures are left out.

## How it's made

| File | What |
| --- | --- |
| `reel.c` | finds the pictures and the sound in a file, and their times |
| `h264.c`, `h264tab.h` | the pictures, from ITU-T Recommendation H.264 |
| `aac.c`, `aactab.h` | the sound, from ISO/IEC 14496-3 |
| `hands.c` | what the three helpers do: sound first, then pictures, then making them the size of the window, in strips |
| `player.h` | the program's side: reading the disk, feeding the sound, whose clock everything goes by |
| `house.h` | the curtains, the lamps, the sign, the seats |
| `subs.h` | subtitles |
| `film.c` | the window, the programme, the controls |

It's the first program with **helpers** ([NATIVE.md](NATIVE.md)): the
desktop stays on the first core, and the film has the other three. Two or
more work on the same picture, a row apiece, each a little behind the one
above.

`tests/host/test_film.py` makes films of nine kinds with ffmpeg and wants
each picture the same to the last bit, with helpers and without; the sound
within 90 dB; each packet of four kinds of file in its place; and then
damaged films, sound and subtitles by the thousand.
