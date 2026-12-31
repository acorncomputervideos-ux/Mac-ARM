# VECTOR: Beyond the Grid

(c) 2026 Indigo Computers. A Ninefold OS original game, in `apps/vector`. The
code, story, characters, levels, pictures, sounds and music were all made for it.

The Architects built a world in which everything talked to everything else, and
the Nexus, in the middle, kept it in the air. Then the Nexus went out. Two
hundred and fifty years later a very small repair robot is switched on by
accident. It has one large eye, no words, and a job to do. Something called the
Null would rather it did not.

## What there is

Four worlds of five levels each: Verdant Isles, Machine Works, Sunken Kingdom and
the Central Core. In each world three levels, a boss, and a level behind a door
that opens for those who found all nine of its Nexus records. Four abilities come
one at a time (double jump, ground pound, dash, pulse), and crystals buy the rest:
a fifth cell at 100, a magnet at 250, a wider spin at 450, a sixth cell at 700.
There are three endings, a rank for each level, a race against the clock in each
one already finished, a library of records, a who's who, a sound test, and a coat
of gold paint for those who find everything. Three games can be kept.

| To | Keys | Controller |
|---|---|---|
| go | arrows, or W A S D | left stick |
| jump, and later again in the air | Space | A |
| spin | X | X |
| dash | C or Shift | B |
| ground pound, in the air | V | either trigger |
| pulse | F | Y |
| look round | Q and E | bumpers, or the right stick |
| wait | P | Start |

Command-F fills the screen.

## How it is made

- `world.h` and `bosses.h` are the rules, in whole numbers, sixty steps a second.
  The same keys always give the same run, which is how the demonstration on the
  title screen works (`demo.bin`).
- `gfx.h` draws triangles into a picture of 384 by 240: texture mapped with 256
  colours and no smoothing, light by the corner, fog into the sky. It is drawn by
  the processor, so it needs no 3D chip. `scene.h` puts the worlds together.
- `game.h` is all the screens, the story, the saves and the ranks; `words.h` is
  every word in it. `vector.c` is the window, the keys and the band.
- `build.py` and `levels.py` build the levels, `art.py` the textures, the lettering
  and the pictures (`art.gen.h`), `music.py` the nine tunes, `resources.py` the
  sounds. VECTOR's voice is made of syllables, each a note that slides.

## Tests

`tests/host/test_vector.c` plays every level the way a person would, with no more
than VECTOR has been given by then: it must reach the end, every record and every
crystal, and beat each boss. `tests/host/test_vectorgame.c` goes from the first
screen to all three endings by the keys alone, does those runs again with
everything drawn, and then lets a cat loose on the keyboard.
