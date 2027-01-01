# Game controllers (1.7)

Plug a controller into a USB socket and it works: in the games, in the
Finder, and in programs that were made long before it.

![The Controllers control panel](media/ninefold-controllers.png)

> **What has been tested.** Pretend controllers of all three kinds below run
> through the real USB driver in QEMU (`make test-usb`), and the panel and three
> of the games were looked at in the emulator. **No real controller has been
> plugged into a real Pi yet.** The bytes come from what Linux's drivers say
> about them.

## Which ones

| Kind | How |
| --- | --- |
| Ordinary USB (HID) gamepads and joysticks, including PlayStation 4 and 5 ones | by what the controller says of itself |
| Xbox 360 by cable, and the many that call themselves "XInput" | its own protocol (`src/kernel/xpad.c`) |
| Xbox One and Series by cable | its own protocol; it has to be greeted first |

Up to four at once. Not handled: Bluetooth controllers, the Xbox 360's wireless
receiver, PlayStation 3 and Switch Pro controllers (those two want a
greeting of their own), lights, motion and the touchpad.

A program can have a controller shake with `NFRumble` (1.8.11): PlayStation 4 and 5
and Xbox ones do. It has not been tried with a real one by its author.

## What the controls do

The left stick moves the pointer, slowly near the middle and quickly at the rim. A clicks, B is
Escape, X Space, Y and Start Return, the left bumper is a right click, the
direction pad is the arrow keys and the right stick scrolls. That is enough to
use the whole computer, and any game that is played with the mouse.

Home, or Back and Start held together, opens the Games Room from anywhere, and
goes back to it from a game that was opened there (2.0).

Games played with keys have settings of their own, which come into force when
the game is in front:

| Game | |
| --- | --- |
| Games Room | stick or pad along the shelf, A plays, X or Y shows the trophies, the shoulders change shelves, B goes back ([GAMESROOM.md](GAMESROOM.md)) |
| Edwin's Night Out | stick or pad to run, A to jump, X or B to pounce, Start to pause |
| Edwin's Night Out 3D | the same, and the shoulders or the right stick look round him |
| It Was Like That | stick or pad to walk and sit, A to jump, X to paw, B to look innocent, Y to demand food, right shoulder for zoomies, left for a hairball |
| New Balls Please | stick to run and to aim; A drives (and serves), B slices, Y lobs, Start waits. A second controller is the second player |
| VECTOR | stick to walk, A jumps, X spins, B dashes, either trigger pounds, Y lets the pulse go; the bumpers and the right stick look round, Start waits |
| Square Go | stick to walk, jump and crouch, and back to guard; A light, X heavy, B Special, Y huff, Start waits. The first controller is on the left, the second on the right |
| Slime and Punishment | stick to crawl and aim; hold A or a trigger for more puff, B hops, Y hops backwards, X opens the bag, left bumper is the next snail, right bumper the fuse |
| Skirting Board Grand Prix | stick to steer; right trigger or X goes, left trigger or B brakes, A uses the parcel. A second controller is the second player |
| Night Fair | bumpers or triggers for the flippers, A for the plunger, X and Y to nudge, Start to begin |
| Paper Wings | stick to fly, A Space, Start Return, Back to pause |
| Doom | left stick walks and sidesteps, right stick turns, right trigger fires, B opens doors, left trigger runs, Y the map; A chooses in the menus |
| Green Baize, Corner Pocket | left stick aims, A or the right trigger strikes, the pad is spin and lift, the right stick the pointer |
| Nimby, Waddlers | the pointer, with the arrows on Nimby's right stick |

## The Controllers control panel

In the Indigo menu, under Settings. The picture moves as the real one does. Choose a program at
**Used in**, then what each control does there: a click, the wheel, or any key
(choose "A key of the keyboard..." and press it). What is set for "Everything
else" holds for every program without settings of its own. **Usual Settings**
puts them back.

HID doesn't say which button is where, only its number. Ninefold knows the
three usual orders; if the wrong button lights up, **Set Up Buttons** asks for
each in turn and remembers it for that kind of controller.

It is all kept in `ninefold/controllers.txt`.

## How it works

A program sees keys and the pointer, never a controller, so nothing had to
change in any of them, 68k and PowerPC ones included.

| File | |
| --- | --- |
| `src/kernel/hidreport.c` | reads the controller's report descriptor: axes, buttons, hat |
| `src/kernel/xpad.c` | the Xbox protocols |
| `src/kernel/gamepad.c` | buttons and sticks into keys, clicks, the wheel and pointer movement, by a map |
| `src/ui/padpanel.c` | the maps, the panel, the file |

When another program comes to the front, or a controller is pulled out, every
key it held is let go. Two controls may hold the same key: it goes up when the
last does.

`tests/host/test_gamepad.c` checks the descriptors, the maps and the timing, and
feeds 60,000 spoilt descriptors through it all. `tests/usb-virt/pads.py`
is the pretend controllers. `tests/pretend/gamepad.h` is one for the
emulator, which has no USB there (build `gamepad.c` and `padpanel.c` with
`-DGAMEPAD_PRETEND`).

All of it is original code. Linux's `xpad.c` and `hid-playstation.c` were read for
facts only: what the bytes mean and what an Xbox One controller must be told.
