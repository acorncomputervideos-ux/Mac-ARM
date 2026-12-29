# Hellcat

A three-dimensional shooting game with a cat in it (`apps/hellcat`). All of it
is original: the engine, the places, the pictures, the noises, the music and
the jokes. It is not a port of anything and holds nothing of anybody else's.

It is three o'clock in the morning. Edwin is up, obviously, and somebody has
left a cat flap open in the coal cellar. There are nine circles, and nine lives.

## Playing

| | |
|---|---|
| W, S, A, D | go, and step aside |
| the mouse, or the arrows | look round |
| click, Control or F | claws, or whatever he is holding |
| Space, twice | jump, and jump again in the air |
| E | scratch at a wall that looks odd |
| Q | meow: they stop and stare; those asleep wake |
| 1 to 6, R, the wheel | another weapon |
| Shift | walk softly |
| Tab | where he has been |
| P, Escape | a nap |

Walk into the rope of a scratching post and he climbs it. Fish mend him. Blue,
yellow and red doors want the fish, mouse and bird tags.

Two cats can play at once, one above the other on the screen: one has W, S to
go, A, D to turn, Q, E to step aside, F to fire, G to jump, R for the next
weapon and T to meow; the other the arrows, comma and full stop, Return,
slash, the apostrophe and the semicolon. Two controllers work too.

There is a secret place, for those who look, or who can count like a band
from Toronto.

## How it is made

`forge/` is a program for the computer that builds Ninefold. It draws the
textures, models the beasts and things out of balls and tubes and takes their
pictures from all sides (so nobody is made of flat triangles), hollows the
places out of blocks and works out how the lamps light every wall, shadows and
bounced colour included. The game holds only the results, packed.

- `level.h` is what a place is: 80 x 80 m and 16 m high, a metre across and
  half a metre up at a time; rooms may be above rooms.
- `world.h` is the rules, in whole numbers.
- `render.h` draws walls, floors and roofs at any angle with their light, then
  the pictures, sorted by depth, with 15-bit colour and a little grain.
- `view.h` puts a place, his paws and the dials on the glass; `game.h` is the
  evening from the title to breakfast; `hellcat.c` is the window and the keys.
- `music.py` and `sounds.py` make the tunes and noises from arithmetic.

It draws a small picture (at most 480 dots across) that is shown enlarged, by
one processor.

## Tested

`tests/host/test_hellcat.c` has a pretend player who finds his own way through
all nine circles by the game's rules, with nobody there and then with
everybody there, and checks that every tag, weapon, secret and way out can be
got to and that no beast stands in a wall. It found a door that opened into a
corner, a way out over lava and two mice shut in a staircase. Every screen is
drawn in five sizes under the sanitizers. It has not been timed on a real Pi
400, and the sounds were measured, not listened to.
