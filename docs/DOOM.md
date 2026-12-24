# Ninefold Doom (1.0): a port of the Doom engine

A program of its own (`Ninefold Doom 1.0.nfapp`, for the Installer of
Ninefold 1.0 and later). What is whose:

| Part | By | Licence | Where |
|---|---|---|---|
| The engine | id Software; Simon Howard and others (Chocolate Doom); ozkl and others (doomgeneric) | GNU GPL 2 | fetched, compiled unchanged |
| Two games: levels, pictures, sounds, music | the Freedoom project | BSD-style | fetched, in the package |
| `apps/doom/`: window, keys, mouse, sound, synthesizer, small C library | this project, from scratch | MIT, like the rest here; under the GPL 2 as part of the program | here |
| Doom's own levels (`DOOM.WAD`, `DOOM2.WAD`) | id Software | not free | **not here**; bring your own |

The program that the parts make together is under the GPL 2, so its package
holds the licence and all of the source (`Doom Files/Source code.zip`).
It is neither made nor approved by id Software or by Freedoom.

## Playing

| | |
|---|---|
| Arrows, or W A S D | walk and turn (A and D step sideways) |
| Control | fire |
| Space or E | open doors, press switches |
| Shift | run |
| `,` and `.` | step sideways |
| 1 to 7, or the scroll wheel | weapons |
| Tab | the map |
| Esc | the game's menu: new game, save, load, sound |
| F2 F3 / F6 F9 | save, load / at once |
| Command-F | whole screen or window |
| Command-Q | quit |

On the whole screen the mouse turns, its button fires and its other button
opens; "The Mouse Turns" in the Game menu switches that off. The system has
no way for a program to hold the pointer, so at the side of the screen the
turning just goes on. The game waits while another program is in front.

Saved games and settings are in `ninefold/Preferences/Ninefold Doom`, those
of each game under its own name.

## Other games and add-ons

The program looks for `.wad` files in `Applications/Doom Files`,
`Documents`, `Documents/Doom` and at the top of the card; Add... finds one
anywhere else. Whole games (IWAD) go in the list; an add-on (PWAD) is played
on top of the chosen game. The engine keeps the limits of the original, so
add-ons need to be "vanilla compatible".

## Building

    scripts/fetch-doom.sh     # the engine at a fixed commit, Freedoom 0.13.0 by its SHA-256, into ports/
    make doom                 # build/Ninefold Doom 1.0.nfapp
    make doom-check           # the engine on this computer, all 68 levels, AddressSanitizer

Ordinary `make` and `make test` need none of this. The source in the package
builds without the rest of Ninefold: `make -f apps/doom/build.mk`.

## How it works

- `glue.c` stands in for the engine's `i_*.c`: picture, keys, time, sound,
  memory (24 MB if there is as much), leaving. `port.h` is all that it and
  the Ninefold side know of each other.
- `doom.c` enlarges 320 x 200 to 4 to 3 with whole-number arithmetic: hard
  edges, mixed only where a screen pixel falls across one.
- `synth.h` plays the music (MUS or MIDI) with two-operator FM voices, made
  from the instruments in the game's own GENMIDI table; the sound chip of the
  time worked that way. It is written from the idea and is no chip emulation.
- `libc/` and `libc.c` are the few C library functions that the engine
  wants, over the File Manager and Memory Manager. Programs may not use
  floating point here: the engine's few settings of that kind are whole
  numbers.
- `synth_tables.h` is made by `tables.py`.

## Tested, and not

`tests/host/test_doom.c`: pitch, bend, loudness, timing, printing and
scanning, 12,000 pieces of broken music. `make doom-check`: every level of
both games played at random, saving and loading; one known harmless reading
past a table by the original is allowed. In QEMU: installing the package,
both games, window and whole screen, saving, loading, the codes, quitting.
QEMU has no sound here and no real mouse: how those feel on a Raspberry Pi,
and the speed there, is not tested yet. Playing over a network is not made.
