# VECTOR: Beyond the Grid

(c) 2026 Indigo Computers. A Ninefold OS original game, in `apps/vector`. The
code, story, characters, levels, pictures, sounds and music were all made for it.

The Architects built a world in which everything talked to everything else, and
the Nexus, in the middle, kept it in the air. Then the Nexus went out. Two
hundred and fifty years later a very small repair robot is switched on by
accident. It has one large eye, no words, and a job to do. Something called the
Null would rather it did not.

## What there is

It opens with a film of half a minute, cut to its own music, which any key ends;
left alone, the title shows it again in turn with a demonstration. Each boss
makes an entrance the first time it is met (a key cuts that short too), the last
blow is slow, and VECTOR, left to himself, turns round, waves, taps his foot,
stretches, cleans his window, dances when he thinks nobody is looking and at last
sits down and nods off. He skids, teeters on edges, and shakes himself dry.

Four worlds of five levels each, and the Ore Run between two of them: Verdant Isles, Machine Works, Sunken Kingdom and
the Central Core. In each world three levels, a boss, and a level behind a door
that opens for those who found all nine of its Nexus records. Four abilities come
one at a time (double jump, ground pound, dash, pulse), and crystals buy the rest:
a fifth cell at 100, a magnet at 250, a wider spin at 450, a sixth cell at 700.
There are three endings, a rank for each level, a race against the clock in each
one already finished, a library of records, a who's who, a sound test, and a coat
of gold paint for those who find everything. Three games can be kept.

And between the Smelter and the Foreman there is the Ore Run: a cart, a mile and a
half of somebody else's railway, and no brakes. The cart goes by itself; jumping
takes it along (`cart.h` is its rules, `ride.h` draws the line, `mine.py` lays it).
Feet are heard on what they land on, and a controller with motors in it feels it.

The camera stays behind and well above him, so that he can be seen to land. It
looks a little ahead of where he is going, follows the ground he left and not
every hop, tips up towards what is above and rises over what is below, and turns
as a head does. It comes round towards the way on when he goes that way, and
leaves him alone when he doesn't. Since 1.6 every part of it has a speed that
builds up and dies away, so that it never starts or stops with a jolt.
What comes between it and him, be it a wall, a crate or a boss, is thinned out to
a pattern of dots round him (`veil` in `gfx.h`), and so is anything it nearly
touches.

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

With a controller he goes exactly where the stick is leaned, and as fast as it is
pushed; the right stick turns the camera slowly or quickly in the same way (1.6).

Command-F fills the screen.

A jump out of a dash is a long one: he keeps the speed until he lands. Machines
seen to one after another, with no more than three seconds between them, are
counted on the screen, and every fourth is worth a cell; one that is knocked away
takes the next with it. Crystals picked up one after another go up the scale.

## How it is made

- `world.h` and `bosses.h` are the rules, in whole numbers, sixty steps a second.
  The same keys always give the same run, which is how the demonstration on the
  title screen works (`demo.bin`).
- `gfx.h` draws triangles into a picture of 384 by 240: texture mapped with 256
  colours and no smoothing, light by the corner, fog into the sky. It is drawn by
  the processor, so it needs no 3D chip: the triangles go in a list, and all four
  cores paint it in bands while it is still being made (1.6). `scene.h` puts the worlds together.
- `game.h` is all the screens, the story, the saves and the ranks; `words.h` is
  every word in it. `film.h` is the film, the entrances and the slow last blow: the
  world waits meanwhile, so the rules never hear of it. The runs in the film are
  real ones (`film.bin`, made by `film.py` from what the test's player pressed;
  it and `demo.bin` are made again when the way he moves is changed). `vector.c` is the window, the keys and the band.
- `build.py` and `levels.py` build the levels, `art.py` the textures, the lettering
  and the pictures (`art.gen.h`), `music.py` the eleven tunes, `resources.py` the
  sounds. VECTOR's voice is made of syllables, each a note that slides.

## The booklet

**VECTOR Booklet** (`apps/vectorbook`) comes in the same package: the box and its
manual, sixteen pages, whose leaves turn. `book.html` is the pages as written and
`book.sh` makes the pictures of them that the program shows. Its art is the game's
own drawing, made large.

## Tests

`tests/host/test_vector.c` plays every level the way a person would, with no more
than VECTOR has been given by then: it must reach the end, every record and every
crystal, and beat each boss. `tests/host/test_vectorgame.c` goes from the first
screen to all three endings by the keys alone, does those runs again with
everything drawn, and then lets a cat loose on the keyboard.
`tests/host/test_vectordraw.c` has one core and then several draw the same
pictures, which must come out alike dot for dot, and measures how the camera moves
on those runs: no jolts, and VECTOR in the picture.
