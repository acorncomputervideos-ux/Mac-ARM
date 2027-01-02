# Bedpan Alley

Run a hospital (original code, pictures, people, illnesses, sounds and music).
Eight places, from a village with eleven colds to the great city, nineteen
things that can be the matter with somebody, and a goose. Needs Ninefold 2.2.2.

- **People come in** with Kettle Knees, a Frog in the Throat, Cold Feet or
  their Head in the Clouds. Find out what it is, cure it, and they pay.
- **Build** rooms by drawing them on the floor. Each furnishes itself; press on
  a wall to move its door.
- **Hire** doctors, nurses, porters and receptionists. They find their own
  work, get tired, and have habits. Pick them up and put them elsewhere.
- **The Shed** is where new machines are thought of.
- **Every place has goals**, and up to three stars for meeting them.
- Coach parties, a man from the Ministry, somebody off the television and the
  goose turn up when they feel like it.
- Nobody dies. The ones who can't be cured go to the big place down the road.

| | Mouse | Keyboard | Controller |
|---|---|---|---|
| Choose | Click | | Left stick and A |
| Look around | Drag empty floor | Arrows | Right stick |
| Rooms, things, staff | Click | R, T, S | Y and the shoulder buttons |
| Books, rules | Click | B, P | |
| Turn a thing | Right click | X | Left trigger |
| Stop the clock | Click | Space | X |
| Speed | Click | 1, 2, 3 | |
| Low walls | Options menu | V | |
| Back, and the menu | | Esc | B |
| Full screen | Options menu | F | Click the right stick |

It is saved when you leave, and can be carried on from the title. Leave the
title alone and somebody else runs a hospital for you to watch.

## How it is made

`world.h`, `tables.h` and `sim.h` are the hospital: whole numbers, thirty
steps to the second, and everything in one structure, so that saving is
copying. `robot.h` can run one by himself; the title and the tests are his.
`view.h` draws it at 640 by 360 from a corner, `game.h` has the buttons and
boards, `words.h` what is said, and `bedpan.c` is the window, shown at
whatever size there is with only the points on an edge blended.

The pictures are `art/bedpan`: small models of boxes, balls and rods, turned
into pixels with a ramp of six shades a colour. `python3 art/bedpan/pics.py`
makes them again (it needs numpy).

The two tunes are `music.py`, played by VECTOR's studio from recordings their
makers gave to everybody (CC0). The sounds are arithmetic, in `resources.py`.

`tests/host/test_bedpan.c` has the robot win all eight places, then lets
somebody meddle with them, and adds everything up as it goes.
`tests/host/bedpan_look.c` presses buttons at random, and takes pictures.
