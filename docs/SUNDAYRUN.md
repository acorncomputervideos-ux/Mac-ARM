# The Sunday Run

An arcade racer for Ninefold (original code, pictures, sounds and music).
Gran's sports car has been borrowed, Edwin is in the front seat, and tea is
at a fixed time. Needs Ninefold 2.2.2.

- **A run** is five stretches of road. At the end of each the road forks, so
  there are twelve places, sixteen ways through and three ways home. Every
  checkpoint adds time; beating Morag (in yellow) to it adds more.
- **Overdrive** fills from slides, near misses and tins of fish.
- **Wardens** come overhead after the first stretch. Staying in the light
  costs time: weave, slide or use Overdrive to shake them off.
- **Against the clock**: any place already seen, with a ghost of the best go.
- **Left alone** it plays to the room, as an arcade cabinet would: the title,
  drives through several places, the best runs and how to drive. Anything
  pressed brings the menu; the menu goes back to it after 25 seconds.

| | Keyboard | Controller |
|---|---|---|
| Steer | Left, Right | Left stick |
| Go | Up or Z | A or right trigger |
| Brake (dab it in a bend to slide) | Down or X | B or left trigger |
| Overdrive | Space | X, Y or a bumper |
| Wait | P | Start |
| Full screen | F | Click the right stick |

## How it is made

The road is the sort drawn a line at a time, 480 by 270, and shown at
whatever size there is (`road.h`, `gfx.h`); places are strings of letters
(`places.h`); `drive.h` is the car, `run.h` and `screens.h` the game and
`sundayrun.c` the window. The cars and scenery are modelled and painted by
`cars.py`, `land.py` and `art.py`, and the music is written and played by
`music.py` with VECTOR's band (docs/VECTOR.md names the recordings).

The lettering (`letters.h`, `apps/common/eightbit.py`) is an original 8 by 8
alphabet, drawn at the size of the screen and not of the picture, with the
corners of its dots neatened once.

`apps/sundayrun/prev.c` drives it on the workbench and hands out pictures;
`tests/host/test_sundayrun.c` drives every way home, every place against the
clock, the attract mode twice round and a minute of a cat on the keyboard.
