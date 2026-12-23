# Oompah: making music (0.99)

**Oompah** (`apps/oompah`, creator `NfOm`) is Ninefold's music maker: a band of
four, a drummer, and a grid to write notes on. The program, its instruments
and its tunes are original. Nothing in it is recorded: every sound is worked
out as it is played.

![Oompah](media/oompah.png)

## Using it

- **Four tunes** come with it, in the card's `Documents/Tunes`: Town Band, Night
  Bus, Coin Slot and Cat Asleep. Double-click one, then press Space.
- **Notes.** Click in the grid to put one in; keep the button down and pull to
  make it longer. Drag a note to move it, drag its right end to change its
  length, click it to take it out. The keys on the left can be played. Rows
  outside the key are darker, and the key's own note is yellow. The other
  players' notes show faintly behind.
- **The band.** Five players, drawn a dot at a time, each hold what they have
  been given and play when it sounds. Click one to write for them. The name opens the list of
  fourteen instruments. **Loud**, **Side** (left to right) and **Echo** are
  each their own, and **Rest** has them sit out.
- **Drums.** Click for a loud stroke, again for a soft one, again for none;
  drag to go on doing the same. Shift-click begins with a soft one.
- **Parts and the song.** A part is two bars, and there are twelve, A to L.
  Double-click a part to put it in the song after the place chosen; drag the
  letters below to put them in another order; Delete takes one out. **Song**
  plays them in turn, and **Part** plays one round and round while you work.
- **Playing it in.** The letter keys are a piano: `A` to `'`, with the black
  notes on the row above; `Z` and `X` go down and up an octave, and `1` to `5`
  choose the player. With **Record** on and the tune playing, what you play is
  written down at the nearest sixteenth.
- **Stuck?** **Make Up a Tune** (⌘T) writes chords, a bass line and a melody in
  the key, and **Make Up Drums** (⌘D) a beat. They are undone like anything
  else (⌘Z, forty steps).
- **Send to Jukebox** (⌘J) makes a recording of the song in the card's `Music`
  folder, where [Jukebox](MUSIC.md) finds it. **Save as Sound…** puts it
  somewhere else. It is a WAV file, 44,100 samples a second in stereo, about
  10 MB a minute, which any computer plays.

## How it works

- `tune.h` is the tune and its file, `synth.h` the instruments, `band.h` the
  pixel art, a letter to a dot, and `oompah.c` the
  window. The first two know nothing of the Toolbox.
- A tune's file (`.oom`) is plain words, a line a thing, and can be read or
  written by hand. `tools/tunes.py` writes those on the card.
- All of the sound is made in whole numbers: square and saw waves with their
  corners rounded (so that high notes don't whistle), one wave bending another
  for bells and the electric piano, a string that is a loop of noise dying
  away, a filter that opens and shuts, drums from sines and noise. Twenty-eight
  notes sound at once. When all of it together is too loud it is pressed down,
  not cut off.
- The yellow bar shows the step being *heard*, which is up to a tenth of a
  second behind the one being made.

`tests/host/test_oompah.c` measures every instrument over four octaves (in
tune to a few hundredths of a half-step, about as loud as each other, silent
when let go), checks that steps begin within two samples of when they should
at any speed and swing, that everything at once stays inside the range, that
tunes come back from their files the same, and that damaged files do no harm.
The recording made by the program under QEMU was the same, byte for byte, as
that made on a PC.

## Not done

- There is no MIDI, in or out, and no way to use recorded sounds.
- A bar is always four beats, and sixteenths are the shortest notes.
- It has not been heard on a real Pi yet; QEMU's has no speaker.
