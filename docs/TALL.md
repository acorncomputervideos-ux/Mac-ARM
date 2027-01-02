# Must Be This Tall

Run a seaside funfair (original code, pictures, rides, people, sounds and
music). Thirteen rides, roller coasters off the shelf or built a piece at a
time, seventeen stalls and ornaments, eight parks, and a big goose with
somebody in it. Needs Ninefold 2.2.2.

- **Put down a ride**, then drag an orange queue from its door to the grey path.
- **Roller coasters**: pick one of four, or build your own out of hills, bends,
  drops and loops. "Finish it for me" finds the way home. A chain pulls the
  cars up the hills; after that it is only weight, and a loop wants speed.
- **Everything has a height stick.** A tall hat helps.
- **Chips, tea, loos, benches, bins and lamps**: the longer they stay, the more
  they spend. Press on anybody to read their mind.
- **Fixers** mend, **sweepers** sweep, and the **goose** cheers up a queue.
- It rains (put the brollies up, and the price of them) and it gets dark.
- **Every park has goals**, and up to three stars for meeting them.
- School buses, the Safety Inspector, seagulls and somebody off the television
  turn up when they feel like it.

| | Mouse | Keyboard | Controller |
|---|---|---|---|
| Choose | Click | | Left stick and A |
| Look around | Drag empty ground | Arrows | Right stick |
| Rides, stalls, paths | Click | R, T, P | Y and the shoulder buttons |
| Staff, books | Click | S, B | |
| Turn a thing | Right click | X | Left trigger |
| Stop the clock | Click | Space | X |
| Speed | Click | 1, 2, 3 | |
| Back, and the menu | | Esc | B |
| Full screen | Options menu | F | Click the right stick |

It is saved when you leave, and can be carried on from the title. Leave the
title alone and somebody else runs a park for you to watch.

## How it is made

`world.h`, `tables.h` and `sim.h` are the park: whole numbers, thirty steps to
the second, and everything in one structure, so that saving is copying. A
coaster is a string of letters, a piece to a letter; `world.h` lays it out as
points a little apart, and works out how fast the cars go at each from how far
they have come down. `robot.h` can run a park by himself; the title and the
tests are his. `view.h` draws it at 640 by 360 from a corner: every dot knows
how near it is, so rails go through the legs of the wheel without any sorting.
At night the whole picture goes through a darker table of colours, except near
a lamp. `game.h` has the buttons and boards, `words.h` what is said, and
`tall.c` is the window, shown at whatever size there is with only the points on
an edge blended.

The pictures are `art/tall`: small models of boxes, balls and rods, turned into
pixels with a ramp of six shades a colour, by the kit of Bedpan Alley.
`python3 art/tall/pics.py` makes them again (it needs numpy).

The two tunes are `music.py`, played by VECTOR's studio from recordings their
makers gave to everybody (CC0), a small old organ among them. The sounds are
arithmetic, in `resources.py`.

`tests/host/test_tall.c` sends every coaster round, scribbles three hundred more
and has them finished, then has the robot run all eight parks for years, and
adds everything up as it goes. `tests/host/tall_look.c` presses buttons at
random, and takes pictures.
