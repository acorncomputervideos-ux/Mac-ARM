# No Fault Found

A computer repair shop, for four weeks of March 1985 (original code,
pictures, sounds, music and computers; no real maker or machine is in it).
Your uncle has gone to Tenerife and left you the keys, the rent and the cat.
Needs Ninefold 2.2.2.

- **Somebody comes in** with one of eight computers and says what is wrong
  with it. They are guessing.
- **On the bench**: switch it on and read its screen, take the lid off, and
  then *Look*, *Meter*, *Press*, *Clean* or *Swap* each part. Some faults show;
  others only the meter finds, with the power on, and hands inside with the
  power on are a mistake.
- **Parts** come from the catalogue next morning, or from the big shop across
  the road at once, for double.
- **The bill** is fair, cheeky or kind. People talk.
- **Some have no fault at all.** What you say then is up to you.
- The rent is on Fridays. There are four endings.

| | Mouse | Keyboard | Controller |
|---|---|---|---|
| Choose | Click | Arrows and Return, or a red letter | Stick and A |
| Tools | Click | 1 to 5, or Space | X |
| Switch on or off | Click | O | Y |
| Back | The button | Esc | B |
| Full screen | Options menu | F | Click the right stick |

## How it is made

Everything is drawn at 640 by 400 in the sixteen colours of a 1985 graphics
card, and `nofault.c` shows that at whatever size there is, blending only the
points that fall on an edge. `cases.py`, `people.py`, `scenes.py` and
`art.py` draw the pictures with `ega.py`, which mixes colours by dithering.
`words.h` has everything anybody says, `game.h` is the shop and `screens.h`
what you see. The sounds (`resources.py`) are square waves and hiss. The two
tunes (`music.py`) are made as the sound cards of the time made them, one
wave bending another: there are no recordings in them.

`prev.c` plays it on the workbench and hands out pictures.
`tests/host/test_nofault.c` tries every fault on every computer, keeps six
hundred shops open for four weeks each (honestly, cheekily and hopelessly),
and lets a cat loose on the keyboard.
