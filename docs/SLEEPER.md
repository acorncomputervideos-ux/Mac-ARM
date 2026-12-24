# Death Takes the Sleeper

Mr. Anatole Tessel's second case: a point-and-click murder mystery on a night
train, stuck fast in the snow on New Year's Eve, 1927. The story, the people,
the pictures and the music are original (the tune at the very end is Auld Lang
Syne, which is traditional). **This page gives nothing away; `story.txt` gives
everything away.**

There are sixteen people to meet, one of them by telephone, and twenty-two
scenes: a platform, two corridors, seven berths, the dining-car, the galley,
the guard's van, the snow, a signal box... There is a notebook that says what
is still to be done and who is who, and a board, where cards that belong
together are joined with string. When you know why, with what, where and when,
you may give the constable a name. There are eight wrong answers, each with an
ending of its own, and after any of them you may think again. It takes an
evening. Edwin is on the train.

## Playing

As in [Death Keeps Time](TESSEL.md): press a verb and then a thing, or just a
thing; the other mouse button looks. Command-B is the notebook, Command-D the
board, Command-K shows what can be pressed, Command-R reads again what has
been said. The case is kept by itself when you leave it (Go On), and Save
makes a document of it.

## How it is made

`sleeper.c` is two lines: it is the first case's program (`apps/tessel`) built
with `BOOK` 2. Each thing that differs between the books has its place:

- `story.txt`: everything that is said and done, in the little language that
  [TESSEL.md](TESSEL.md) describes; `tell.py` packs it, with `apps/tessel/story.py`
- `train.py`: the places, painted by the tools of the first case (`brush.py`)
- `folk.py`: the people, on the first case's bodies; `bits.py`: what is in
  his pockets
- `paint.py`: all of the pictures, packed for the program
- `band.py`: ten tunes, for the first case's instruments
- `book.h` the title and the names at the end; `reel.h` the opening titles;
  `people.h` who is who; `rest.h` the cat, and what is not in this book (the
  parlour game, the short cases and the album stay in the first)
- `resources.py`: the sounds, the menus and the rest

A third case would need the same files, and no more.

`tests/host/test_sleeper.c` is the patient fool of the first case, who tries
every verb and every thing upon everything, in a different order each time. He
must come to the end, tie every string and be wrong in all eight ways, and may
not be left anywhere without something to do. It also reads every line for
length, stands at every door, strokes the cat, damages saved cases, and then
presses things at random.
