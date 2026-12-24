# Corner Pocket and Green Baize

Two games with a cue, on one table's worth of code (`apps/cue`, all original:
the sums, the rules, the drawing and the sounds). They are on the shelf of
Corner Shop.

![Green Baize](media/green-baize.png)

* **Corner Pocket** is pool from above: eight ball and nine ball.
* **Green Baize** is a hall in three dimensions: snooker, six reds, eight
  ball and nine ball, with the eye behind the cue, above the table or walking
  round it, in a window or on the whole screen.

Six people wait to be played, from Doris (here for the sherry) to the
Professor (does it with a slide rule). A friend can take turns at the same
machine, and "Practise alone" lets Command-Z take a stroke back. One frame, or
the best of three, five or nine.

## Playing

| | Corner Pocket | Green Baize |
|---|---|---|
| aim | hold the button on the table | drag left and right (up and down raises your eye) |
| aim finely | arrows, or the wheel | arrows |
| play | pull down on the bar at the right and let go; or hold Space and let go; or pull back from the cue ball | the bar, or Space |
| spin | click the big white ball, or W A S D; Esc puts it back in the middle | the same (Esc leaves the whole screen first) |
| cue ball in hand | drag it | drag it |
| view | | 1 behind, 2 above, 3 round the table; wheel, - and = for nearer and farther; F for the whole screen |
| the last stroke again | Command-R | R |

Lines to aim by can be turned off, and there are four colours of cloth.

## Inside

| file | what |
|---|---|
| `balls.h` | the balls: sliding and rolling, spin, cushions, jaws and pockets, 240 steps a second, whole numbers only (a mm is 65536) |
| `rules.h` | whose turn it is, fouls, what is on, free balls, the colours in order, groups, frames and matches |
| `player.h` | the other players: they try strokes on a copy of the table, a few each tick, then miss by as much as their nature has it |
| `look.h` | a ball: which way up it lies, its number or stripe, the lamps mirrored in it |
| `play.h` | the course of a game, the cue, power and spin, the score and the first page |
| `pocket.c` | the table from above |
| `hall.h`, `baize.c` | the hall in three dimensions, and the eye in it |

The hall is drawn without a 3D chip and without a depth for each dot: the
cloth and the floor are level, so along a row of dots they are equally far
away; the rest is flat shapes from the back to the front, and the balls are
spheres worked out dot by dot and sorted by distance.

`test_cue` checks the sums and the rules (a break of 147 among them) and plays
the opponents against each other. `test_hall` runs the two programs
themselves with a pretend system (`tests/pretend/cue`): whole games, a
careless player, and a few hundred eyes anywhere at all, watching that no dot
is written outside the picture. `test_fill` checks the painter's quick way
with plain rows, new with these games, against the slow one.

On a PC a picture of the hall takes about 5 ms; it has not been timed on a
Pi 400.
