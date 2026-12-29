# It Was Like That

A small game about a cat, a shelf and the time. It is three in the morning;
you are Edwin; the human upstairs has work tomorrow. All of it is original:
the code, the design, the pictures, the music and the sounds.

## A night

An hour of the clock is two and a half minutes. Things on shelves slide when
they are pawed, push whatever is next to them along, and fall. What falls
makes a noise, the noise adds up under the bed upstairs, and at the end of it
the light goes on. Then somebody comes down in a dressing gown to look.

What they find matters. Edwin sitting nicely, well away from the pieces, is
believed; Edwin in a box far too small for him, or asleep on a cushion, is
believed at once; Edwin on the move, or beside the mess, is not. Three
tellings-off and the night is over.

There are five rooms, and five things to do in each. Two of the five open the
next room. Everything smashed within a few seconds of the last is worth more.

| Key | |
|---|---|
| arrows, or A and D | walk |
| Space, Up or W | jump; hold it to go higher. With Down: drop through a shelf |
| X or Return | the paw |
| Down or S | look innocent; by a bowl or an open bag, eat |
| M or Q | demand food |
| Z | zoomies, when the bar is full. At 3:33 they come by themselves |
| C | a hairball, for a slipper to find |
| P or Escape | stop for a wash |

There is a red dot, which comes and goes. There is a bag of cheese and onion
McCat's, a make that does not exist. (Real cats should not have onion.) If he
is fed he takes one bite. The hunger bar has never been anything but full.

## How it is made

| File | |
|---|---|
| `scene.py`, `rooms.py`, `bed.py` | the five rooms and the bedroom, drawn in code, with a map of where each lamp's light falls |
| `cat.py`, `things.py` | Edwin, what he breaks, and who comes downstairs |
| `art.py` | all of it into one file, and `art.gen.h` |
| `play.h` | the rules: no drawing and no sound in it |
| `draw.h` | a picture of 640 by 512 dots, lit lamp by lamp |
| `game.h` | from the title to four o'clock |
| `innocent.c` | the window, the whole screen, the keys, the music |

A room is painted once in full light. Each lamp, the moon and the fire have a
map of nine strengths, and the picture is put together again whenever one of
them changes, so the room is really dark until the big light goes on, and the
table lamp really goes out when it is pushed off the table.

`tests/host/test_innocent.c` climbs to every ledge of every room from the
floor, breaks everything on them from both sides, does every task, tries the
box, the cushion, sitting and standing about, and plays nights of nonsense.
