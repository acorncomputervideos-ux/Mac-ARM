# Ninefold Radio

A station that lives in the computer: nine records, silly adverts, letters, a
serial, a forecast for the desktop, and news about what has been happening on
this computer today. It needs no network, and what the news says about you never
leaves the machine.

Everything in it is original: the words (`apps/radio/script.txt`), the music
(`apps/radio/tunes.py`), the people, the shops and the bands. The four voices are
made-up ones, designed from a written description with an open speech model
(Qwen3-TTS) when the lines were recorded; they copy nobody. Edwin does his own.

## Using it

| | |
|---|---|
| Power button, Space, Radio > On | on and off |
| Next, Right arrow, Command-N | past this record, or this bit of talking |
| News, N, Command-R | the news, now |
| The knob, the wheel, Up and Down, + and - | louder and quieter |
| A record, or 1 to 9 | ask for it: it is announced and played straight away |
| Radio > Play When It Opens | whether it starts by itself |

The glass shows what is being said and by whom, or the record and how much of it
is left. Along the bottom go the plain facts that the news is made of. It plays on
behind other programs.

## How it works

- `deck.h` is the desk: two decks for music and one for talking, each an MP3
  decoded a little at a time by `src/media/mp3.c`. The music is turned down when
  somebody speaks, one record fades as the next begins, and the mix goes to the
  Sound Manager through double buffers.
- `show.h` is the running order. It is planned one break at a time as a short list
  (say this, play that, wait until so much is left), and carried out inside the
  mixer, so that the timing is exact.
- The facts come from `NFToday` and `NFTodayOpened` (`src/toolbox/nfsys.h`; new in
  1.9): how long the computer has been on, which programs were opened, whether one
  quit unexpectedly, the Bin, the cat and his fish, the weather on the desktop's
  clock, free space, the network and Safety Net. The newsreader has recorded lines
  for each, and the ones heard least lately are read first. Nothing is made up
  about you: a line goes out only if its fact is so. What the people in it say
  about those facts is another matter.
- The hour is only announced when the computer is online, because then the clock is
  right.

## Making the sound again

```
python3 apps/radio/tunes.py OUT [NAME...]     # the music, to MP3 (needs numpy and ffmpeg)
python3 apps/radio/build.py FOLDER            # the talking: FOLDER has a .wav for each line of script.txt
```

The second writes `audio/voice.bin` and `script.gen.h`, which belong together.

## Checks

`tests/host/test_radio.c` runs an hour of the station at once, with somebody
pressing the buttons now and then: no silence longer than three seconds, nothing
too loud, and every record played. Nobody but the arithmetic has listened to it
on this side: the levels were measured, and a speech recogniser checked each line
against the script.
