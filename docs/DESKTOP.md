# The desktop's extras

Small things that make Ninefold's desktop feel like a lived-in Mac:
Indigo menu items, and (as they arrive) the Finder's Find, aliases, labels
and the rest. Everything here is original code written for Ninefold.
None of it is Apple's code, and none of it copies Apple's artwork. The
ideas are the familiar ones of the classic Mac desktop; the look, the
code and the files are Ninefold's own.

## The Indigo menu

The menu under the logo (1.9; before that it was called the Apple menu and
was one long list). It is the same in the Finder and in every native program:

* the program's own **About…**;
* **Settings** (the control panels), **Desk Accessories** and **Recent
  Items** (the last twelve programs and documents, and *Clear This List*),
  each with a menu beside it;
* **Launcher**, **Chooser**, **Software Update**;
* **Force Quit…** (its keys are shown).

`src/toolbox/indigomenu.c` puts everything after About there: in the Finder
at start-up, in a native program when it calls `SetMenuBar`
(`nf_SetMenuBar` in `src/toolbox/process.c`). A choice among these never
reaches the program. It asks the Finder (`proc_request_open`), which takes
the request on its next turn round its event loop and opens the program or
panel. The menus beside items are the Menu Manager's
(`hMenuCmd`, as in Inside Macintosh), so 68k programs that have some get
theirs too.

**Desk Accessories** lists the programs, and aliases, in the card's folder
`ninefold/Indigo Menu Items`, by name. Drop one in and it is in the menu. A 68k program
sees them where the Desk Manager lists desk accessories
(`src/mac68k/deskmgr.inc`), and choosing one goes through `OpenDeskAcc`. The
folder was `Apple Menu Items` until 1.9: at start-up what is in that one
moves over. (Updates still carry their items under the old name, because the
versions before accept no other.)

Six items come on the card. Each is a small native program in
`apps/da/`, written for Ninefold. Each keeps its data in a file in
`ninefold/Preferences` (the folder beside theirs; the Finder makes it).

| Item | What it does | Kept in |
|---|---|---|
| Note Pad | Eight pages of notes on a small paper pad. Click the folded corner at the bottom left to turn the page (its top half goes forward, its bottom half back), or use the Pad menu. | `Note Pad File` |
| Stickies | Coloured notes for the screen. New Note makes one; drag it, size it from the corner, colour it from the Color menu. Closing one with writing on it asks first. | `Stickies File` |
| Calculator | A twelve-digit calculator. Type or click the keys; Copy and Paste carry numbers to and from other programs. | — |
| Scrapbook | Clippings to use again. Paste adds what is on the clipboard (a picture, else text) as a new page; Copy puts the page showing back; the arrows turn the pages. | `Scrapbook File` |
| Key Caps | The keyboard, with what each key types in the layout chosen in the Keyboard panel. Hold Shift or Option to see the other characters; keys that start an accent are tinted. U.S. is drawn on an ANSI keyboard, the other layouts on an ISO one. | — |
| Puzzle | Fifteen tiles to slide back into order. Shuffle only makes moves a player could make, so every shuffle can be solved. | — |

Notes on how they are built:

* Native programs are built without floating point. The Calculator
  therefore works in fixed point: a 64-bit count of hundred-millionths,
  ten digits before the point. Products and quotients go through 128
  bits, divided by a shift-and-subtract routine of its own.
* Key Caps asks the keyboard layout what each key types, through
  `kbd_key_cap` (`src/toolbox/kchr.c`). That call reads the same
  `'KCHR'` data that typing uses, so it needs no layout tables of its
  own. `GetKeys` now also reports the modifier keys at their virtual key
  codes, as on the Mac, so Key Caps can show Shift and Option held down.
* What they share lives in `apps/da/da.h` (their files, the Quit
  Application event, dragging) and `apps/da/common.py` (the menu bar,
  the About box, `'SIZE'`, `'vers'`, the bundle and the icon family).
  Their icons are drawn by `tools/icons.py`.

The Makefile builds them from the `DA_ITEMS` list. Each entry gives the
program's build name and its name in the menu, which may hold spaces
written as colons: `KeyCaps:Key:Caps`. To add another item, add
`apps/da/<name>.c` and `<name>.py` and put it in `DA_ITEMS`.

## The desktop itself (0.996)

- **Drag from an empty place** on the desktop to draw a selection rectangle, as
  in a window. What it touches is selected. Shift-click adds an icon or takes
  one away; hold Shift while dragging to keep what was selected.
- **Icons can be dragged** wherever you like, several together: the disks, the
  Bin and Ninefold Navigator as well as the things you put there. Their places are
  kept in `ninefold/positions.txt`. *View > Clean Up*, with no window in front,
  puts them back in their columns. In a window, *Clean Up* moves each icon to
  the nearest place on the grid, and *View > by Name* (or by Date, Size or Kind)
  sets them all out again in that order with no gaps, those you had moved as well.
- A disk dragged onto the Bin is still put away. The card that Ninefold started
  from can't be.

## Get Info (0.996)

*File > Get Info* (Command-I) tells about the item selected, in the window in
front or on the desktop; with nothing selected, about the folder shown, or the
start-up disk.

- A file: its kind, size, place, date, and the program that opens it.
- A folder: also how many files and folders are in it, counted for up to a
  second and a half ("More than..." if there were too many).
- An alias: where its original is.
- A disk: how large it is and how much is free, its format, and whether its
  items can be changed.

With Option held, it shows the card itself instead: how it is connected and
divided, for finding out what is wrong.

## When something goes wrong (0.996)

What the Finder can't do, it says in an alert, with the reason and what to do
about it. Of several items it tells only the first that failed. The strip
under a window's title has the number of items (or of those selected), the room
left on the disk, and "locked" if it can't be changed.

## The Special menu with Option

Hold Option and press on *Special* for the tools that try the machine out: CPU
Monitor, Memory Test, Parallel Demo and QuickDraw Demo
([KERNEL.md](KERNEL.md)).

## Opening (0.992)

What is opened grows out of its icon (since 1.8 smoothly; in the oldest looks gray outlines fly from the icon to where
the window will be, for about a quarter of a second), and the window appears.
It is so for programs, documents, disks, the Bin and what the Launcher opens;
a program that is running already only comes to the front. `src/ui/zoom.c`
draws them; the Window Manager calls it just before it first shows a window
(`wm_hooks.showing`), so 68k and PowerPC programs have it too.

## Force Quit (0.994)

Command-Option-Escape (Command is the raspberry key), Control-Alt-Delete, or **Force Quit…** in the Indigo menu, lists the
programs that are running, and says which are not responding. Choose one and
press **Force Quit**: it ends at once, without being asked, so what was not
saved in it is lost. With Shift held too, the program in front ends straight
away and nothing is asked. **Gauges** can do the same. `src/ui/forcequit.c` is the
window; [NATIVE.md](NATIVE.md#how-applications-run) says how a program that
never asks for an event is kept from holding up the rest. The program *Stuck*,
in Test Programs, stops answering on purpose, to try it with.

## Changing programs (2.3)

Hold Command (the raspberry key) or Alt and press Tab: the programs that are
open appear in a row of big icons, the last used first, over full-screen games
too. Tab again or the arrows move along, Shift-Tab goes back, and letting go
changes to the one that is lit. Q asks it to quit, or, when it has stopped
answering, opens Force Quit. Escape changes nothing. A quick tap changes
between the last two without the picture. `src/toolbox/tabkeys.c` listens to
the keys and `src/ui/switcher.c` draws.

## When a program stops by itself (2.3)

An alert says why in plain words and offers **Open Again**, which is the
default, and **Show Report**. The report is a text file in `ninefold/Reports`
(the twenty newest are kept): what happened, when, and for whoever wrote the
program where it was. Find Anything opens the folder as *Crash Reports*.
A program that quits again straight after it was opened is not offered a
third time. A program ended from Force Quit while it was stuck leaves a report
too. `src/kernel/report.c` writes them; nothing is sent anywhere.

## Aliases

File > Make Alias (Command-M) makes "<name> alias" beside each selected
item in a Files window. Opening an alias opens its original: a folder,
a program or a document. Aliases can go anywhere, including the Desktop
Folder and Indigo Menu Items, where an alias to a program puts that
program in the Indigo menu. An alias's icon is its original's, with a
small arrow in the bottom left corner. If the original has gone, the
Finder says so in an alert.

The format is Ninefold's own, not the Alias Manager's `'alis'` record.
An alias is a small file with Finder type `'NfAl'` and creator `'NfFn'`.
Its data fork holds the line `Ninefold alias`, then the full path of
its original. It finds the original by that path only, so moving or
renaming the original breaks the alias. An alias that leads to another
alias is followed, up to four steps. See `files_alias_target` in
`src/ui/files.c`.

## Find Anything (2.0)

Command-Space, in whatever program, or the first of the system's items in the
Indigo Menu. A few letters bring the best matches as they are typed:
programs ("dkt" will do for Death Keeps Time), settings (by other words too:
"dark", "volume"), folders and documents, the words inside text and RTF
documents (up to 32 KB each), songs in the Jukebox's library, letters in
Letterbox's inbox, Daybook's entries, things like Sleep and Empty Bin, and
sums ("15% of 80"). Return or a click opens the one chosen, Command-Return
shows where a file is, Escape (or Command-Space again) goes back to the
program one came from.

`src/kernel/anything.c` lists what there is, in a thread of its own each time
the window opens; until it is done the last list is used. The system's folder
is left out, but for the desk accessories. Songs come from `Preferences/Jukebox
Library`. Letterbox keeps `Letterbox List` (number, sender and subject of the
letters in the inbox, and only if its password is kept too). To open a letter
or a day, the Finder leaves its number in `Letterbox Open` or `Daybook Open`,
and the program looks there when it comes to the front.
`tests/host/test_anything.c` tries the matching, the sums and nonsense.

## Find and Find Again

File > Find… (Command-F) asks for some text and lists the items whose name
contains it, in any letter case (1.8). Show in Folder opens an item's folder
in the Files window and selects it. Find Again
(Command-G) goes on to the next match, through every mounted volume,
and starts from the beginning again after the last one.

The search skips hidden items and names that start with a dot, so it
also skips the Bin. It goes at most 14 folders deep and looks at no more
than 30,000 items each time.

## Cut, Copy and Paste of items

In a Files window, Edit > Copy (Command-C) remembers the selected items.
Edit > Paste (Command-V) then copies them into the folder the window
shows. If that is their own folder, each copy is named "<name> copy",
as with Duplicate. Edit > Cut (Command-X) works the same way, but Paste
then moves the items instead of copying them. From another volume they
are copied and the originals stay where they were.

Copy and Cut also put the items' names on the clipboard as text, one per
line, so they can be pasted into a program. Paste is not offered at the
top level ("All Volumes") or in a Bin.

## Labels

The Label menu gives the selected items one of seven colours, or None.
A labelled item's icon is tinted with its colour (a folder takes the colour
whole), in the Files window and on the desktop, and the menu ticks the
label the selection has. The colour number (1 to 7) is stored in bits
1 to 3 of the item's Finder flags, which is where the Macintosh Finder
keeps it (Inside Macintosh, Finder Interface). Ninefold's colours and
names are its own. A folder's are kept in a "._" file beside it, as a
file's are (since 1.3.3), and go with it when it is moved, renamed or
copied. Items on a read-only volume, and Mac files still packed in a
`.bin`, `.hqx` or `.as` file, can't be labelled.

## Recent Items

Each program and document opened from the Finder or the Indigo menu gets
an alias in `/boot/ninefold/Recent Items`. The newest twelve are kept;
older aliases are deleted. The order is kept in the hidden file
`.order` in that folder, from which **Recent Items** in the Indigo menu is
made each time it opens.

## Spring-loaded folders

While dragging items in a Files window, rest the pointer on a folder (or
on "Enclosing Folder") for a second. The window then opens that folder,
and the drag goes on. Release over an empty part of the window to move
the items into the folder now shown, or over another folder, a disk or
the Bin as usual. Hold Option to copy instead. It works only inside the
Files window, not on desktop icons, and the window does not spring back
when the drag ends.

## Logging in

The welcome at the first start, the login screen, Lock Screen and Log Out have a
page of their own: [WELCOME.md](WELCOME.md).

## Screen saver and Sleep

When nobody has touched the mouse or keyboard for a while, the screen saver
starts. Choose which, and after how long (a minute to an hour, or never), with
**Screen Saver** in the Indigo menu, under Settings; **Try It** shows it at once. The moon on
the Control Strip chooses one too. Programs go on behind it (1.8.4): music plays,
and what is being fetched is fetched.

- **Stars** fly out from the middle, and the time drifts slowly past.
- **Fish Tank** (0.81): fourteen fish of six kinds, weeds and bubbles.
- **Melting Desktop** (0.81): the screen slips down in strips for most of
  a minute, then wells up again from the bottom.
- **Edwin on the Rooftops** (0.997): the desktop's cat walks along the roofs
  of a street at dusk, jumps from ridge to chimney, chases a moth, washes and
  sleeps, while windows light up and go dark. Every few minutes it is another
  street.
- **A Different One Each Time** picks one of them.

Any movement, click or key brings the screen back as it was. The click or key
that wakes it is not passed on.

Special > Sleep darkens the screen at once, in the same way. It does not
turn off the display or slow the processor: Ninefold has no power
management yet.

In `ninefold/settings.txt` the choices are `desktop.saver` (minutes, or
`off`) and `desktop.saverkind` (`stars`, `fish`, `melt`, `edwin` or `any`).
Programs wait while the saver or Sleep is showing; they carry on when it
ends. See `src/ui/saver.c`, `edwinsaver.c` and `saverpanel.c`.

## Control Strip

A small bar at the bottom left of the desktop. Each button opens a menu
(twelve since 0.991, which also redrew the pictures):

- **Programs** – the Launcher's items, all applications, and the Launcher.
- **Sound** – a menu of volumes (Mute, 25%, 50%, 75%, 100%) and Sound
  Settings…. The choice is saved as `sound.volume`, as the Sound panel
  saves it.
- **Network** – a light that is green while Ethernet has an address or
  Wi-Fi is joined. Its menu shows the state of each and opens the
  Network and Wi-Fi panels.
- **Sharing** – green while files are shared, yellow while it waits for
  the network. Its menu shows the address and starts or stops sharing.
- **Disks** – the room left on each; choose one to open it.
- **Activity** – a graph of how busy the processors were in the last half
  minute. Its menu adds heat, memory and how long the computer has been on.
- **Appearance** – a menu of the themes, and Appearance….
- **Desktop Picture** – the pictures in `ninefold/Desktop Pictures`.
- **Keyboard** – the layouts.
- **Camera** – a picture of the screen, of an area, or in five seconds.
- **Edwin** – lets him out, sends him home, gives him a fish; and the eyes.
- **Sleep** – the same as Special > Sleep, and the screen savers.

The tab at the right end folds the strip down to just the tab, and
opens it again. The strip is part of the desktop, so windows cover it.
`desktop.controlstrip = off` in `ninefold/settings.txt` hides it. The
pictures and layout are Ninefold's own (`src/ui/ctlstrip.c`, `src/ui/strip_art.h`); modules
from other programs can't be added to it.

## Launcher

Indigo menu > Launcher opens a window of large buttons, one for each
item in `ninefold/Launcher Items`. One click opens the item, as a
double-click in the Finder would. An alias's button shows its
original's icon, and its name without " alias". The first time
Ninefold starts, it makes the folder with aliases of a few of the
programs in Applications. Add or remove aliases there to change it;
the window reads the folder again each time it is opened from the menu.
`desktop.launcher = on` in `ninefold/settings.txt` opens it at
start-up.

## Chooser

Indigo menu > Chooser shows Ninefold's one printer, PDF File: programs
print to PDF files (see the Print Manager in `src/mac68k/printing.inc`).
The Chooser sets two things, saved in `ninefold/settings.txt`:

- **Paper for new documents** (`print.paper = letter` or `a4`): the
  paper a new print record starts with. Page Setup still chooses the
  paper for each document.
- **Save printouts on** (`print.volume = NAME`): which writable disk
  gets the PDFs, in its Printouts folder. If that disk isn't there, they
  go to Printouts on the start-up card, as before.

There are no network or USB printers: Ninefold has no printer drivers.

## Interface sounds

The Finder plays short sounds when a menu command is chosen, a window opens
or closes, the Bin is emptied and items are dropped into a folder. They are
original sounds synthesized at build time by `tools/sounds.py` as unnamed
`'snd '` resources 8300-8317 in ROM.rsrc (so they are not offered as alert
sounds), and play at the alert volume. Turn them off with **Play interface
sounds** in the Sound control panel, saved as `sound.ui=off` in
`settings.txt`.

## Help balloons

**Help > Show Balloons** turns on help balloons: as the pointer passes
over something, a balloon says what it is and what you can do with it.
They cover desktop icons (the SD card, disks, the Bin, Ninefold Navigator and
items on the desktop), the Control Strip's buttons, the menu bar, window
title bars, close, zoom, collapse and size boxes, the Finder's items (by
kind: folder, disk, application, document, disk image, alias) and each of
the Finder's own windows. **Hide Balloons** turns them off again; the
choice lasts until restart. Pressing the mouse button takes a balloon
away.

The balloon is drawn by `src/ui/balloon.c` into a buffer of its own and
shown as a gfx overlay (`gfx_overlay_set`), composited by `gfx_present`
above the windows and under the pointer, the same way as the pointer
itself, so it never touches what windows or programs have drawn. Programs
get no balloons of their own: the Help Manager calls for programs are
still not there (`HMGetHelpMenuHandle` answers as before).

## Screenshots (0.80)

- **Command-Shift-3** saves a picture of the whole screen.
- **Command-Shift-4** turns the pointer into cross hairs: drag round the
  part you want. Escape gives up.

A camera clicks, and `Picture 1.png`, `Picture 2.png` and so on appear on
the desktop. The keys work in every program. The picture is written by a
kernel thread, so nothing waits for it. The pointer isn't in it, but the
cat is (`src/ui/screenshot.c`, `src/gfx/png.c`).

## Edwin, the desktop cat (0.94)

Edwin is black, with a white spot under his neck. He walks along the bottom of
the screen and the tops of windows, jumps between them, sits, washes, now and
then runs after the pointer, naps on the Bin, and stretches when he wakes.
Stroke him gently with the pointer and he purrs; bowl into him fast and he mews
and flops over. Special > Give Edwin a Fish does what it says: he drops whatever
he was doing. (The sounds are interface sounds, so the Sound panel turns
them off.) He is drawn over everything else, so no program needs to know about
him, and clicks go through him. Special > Edwin the Cat sends him away or calls
him back (`desktop.pet`; `src/ui/pet.c`). `tools/edwin.py` draws his pictures.

Since 1.4 he likes the front window best, and rides it if it is dragged gently.
Hold the pointer near him and he rears up and bats at it. Between ten at night
and six in the morning he mostly sleeps. When Letterbox is open and a new letter
comes, he brings it in his mouth to the window in front and waits two minutes:
click him and Letterbox comes forward (`NFPostArrived`).

Since 1.8.3 he talks. Every minute or three, while he sits, walks or washes, a
speech bubble comes up over his head with a line of terrible advice, a complaint
or just "Meow.": about the program in front, the hour, the full Bin, Christmas,
or nothing at all. Click him and he answers back; stroking, feeding or bowling
into him, and the post, get a remark too. No line comes again until two dozen
others have. He says nothing while he sleeps or a program has the whole screen.
Five meows (`tools/sounds.py`: a buzz through a moving mouth, all arithmetic) go
with it, as interface sounds. Special > Edwin Talks, or the cat in the Control
Strip, hushes him (`desktop.petsay`). The words and the bubble are in
`src/ui/petsay.c`, its overlay (`gfx_say_set`) in `src/gfx/gfx.c`.

Since 1.8.6 he has more than twice as much to say, and worse habits. Some lines
are the start of something (a knock-knock joke, say) and the rest follow one
bubble at a time. He has remarks for rain, snow, thunder and sun, when Desktop
Settings knows the town, and talks in his sleep. Every so often he runs up and
down the bottom of the screen for no reason, most of all between two and five in
the morning. Now and then somebody has left a mug near the edge of a window; he
pushes it, looks at you, pushes it again, and down it goes. (The mug and the bits
of it use the bubble's overlay, so he says nothing till they have gone.) Click
him four times in a minute or so and he grumbles, seven and he leaves for the Bin.

## The Living Desktop (1.4)

Desktop Settings > Living Desktop (also in the Control Strip's picture menu)
shows ribbons of colour that follow the day: pastels at sunrise, bright at noon,
gold and pink at sunset, deep blue and violet at night, by the real height of the
sun for the date. No picture of it is stored: `src/ui/sky.c` paints it, in whole
numbers. The ribbons drift, too slowly to see, so it is never quite the same
twice. A new one is painted a few rows at a time and replaces the last once a
minute, so nothing waits for it. It goes with every theme.

The weather is mostly fine, unless you press **Weather...** and name your town.
Then the town's name is sent once to the free service
[Open-Meteo](https://open-meteo.com), and its place, to a tenth of a degree, every
half hour while the Living Desktop or the desktop's clock shows (`src/ui/weather.c`, over TLS). Of several
towns with a name, the one in this computer's time zone is taken. When it rains
there, the colours turn cooler and drops gather on the glass and run down it; when it snows, flakes fall. Give
no town and nothing is sent.

Settings: `desktop.picture.mode = living`, `weather.town`, `weather.place`. For
pictures and tests, `desktop.living = 1125 4` holds it at a minute of the day and
a weather (0 clear, 1 fair, 2 cloudy, 3 fog, 4 rain, 5 snow, 6 thunder).

## Eyes in the menu bar (0.80)

Two eyes next to the clock follow the pointer, and blink. Special > Eyes
in Menu Bar turns them off (`desktop.eyes`; `src/ui/eyes.c`).

## Snow and lights (1.5)

At Christmas there are fairy lights under the menu bar, snow falls behind the
windows and settles on the tops of them, and Edwin wears a hat. Snow stays on
its window when that is moved, though a good shake gets half of it off, and
Edwin treads it flat. It comes by itself from the 1st of December to the 6th of
January, once the computer knows the date. Special > Snow and Lights turns it
off for that winter, or on at any other time of the year.

It is laid over the picture on its way to the display (`gfx_frost_set` and
`gfx_flakes_set` in `src/gfx/gfx.c`), never drawn in a window, and clicks go
through it. A program with the whole screen has it to itself. `desktop.christmas`
is `auto`, `on` or `off 2026` (`src/ui/christmas.c`,
`tests/host/test_christmas.c`).

## Reminders (0.81)

Daybook ([NATIVE.md](NATIVE.md)) keeps its events in
`ninefold/Preferences/Calendar`. The desktop reads that file, not
Daybook, so a reminder rings its bell and shows its words whether or not
Daybook is open, over whatever program is in front. Return or a click on
OK puts it away and leaves you where you were. Reminders that fell due
while the computer was off are not shown later. The Pi has no clock of
its own: without a network, set the time first (Date & Time).

## Surprises (0.81)

The Bin is heard to enjoy what it is given. There is another in About
This Computer, for anybody who is fond of the number nine: click the 9.
As many times as it says.

## Undo (0.86)

**Edit > Undo** (Command-Z) in the Finder takes back the last thing done
there, and the item then becomes Redo. It works for moving, renaming, moving
to the Bin, Put Away, labels, and for anything made: copies, duplicates,
aliases and new folders, which go to the Bin and are not deleted. An item
gets back its place in its window. The menu says what it will undo ("Undo
Move"). It can't bring back what the Bin was emptied of or what **Replace**
replaced, and if something else has taken the old name it says so and leaves
both alone. (`src/ui/files.c`.)

## Drawers (0.86)

Drag a folder to the bottom edge of the screen and it becomes a **drawer**: a
tab with the folder's name. The folder itself stays where it is.

- Click the tab and the drawer slides up; click its header, press Escape or
  click anywhere else, and it goes down.
- Double-click what is in it to open it, or drag things out of it.
- Drop things on a tab, or in the open drawer, to put them in the folder.
- Drag a tab along the bottom to move it. Drag it up off the bottom and it
  stops being a drawer, and the folder opens in a window.

There can be eight. They are kept in `ninefold/drawers.txt`. Mac OS 8 and 9
had pop-up windows that worked in this way; this is Ninefold's own code
(`src/ui/drawers.c`).

## The busy pointer

Since 0.84 the pointer becomes an hourglass while the computer is busy: the
sand runs through, and it turns over. The artwork is original
(`tools/busyart.py`). It shows when

- the program that is running has not asked for events for half a second:
  reading something big, or working something out;
- the Finder copies files;
- a program sets the system's watch pointer (`GetCursor(watchCursor)`), as
  classic programs do;
- a native program asks for it with `NFSetBusy(true)`, while it is in front.
  Ninefold Navigator does while a page is on its way.

Programs take turns on one thread, so while one is at work nothing else on
that thread runs, drawing the pointer included. A small thread of its own
(`src/ui/busy.c`) watches for that and turns the hourglass on another core.
In the first case the pointer can't follow the mouse until the program is
done; in the others it does.

## The Raspberry Pi's own files

The Pi's firmware looks for its files (`start4.elf`, `fixup4.dat`,
`config.txt`, `kernel8.img`, the `.dtb`, and `brcm` for Wi-Fi) at the top of
the card. Since 0.85 the Finder, its Find command and the Open and Save
dialogs don't show them there, so the card's window holds only your own
things and `ninefold`, the system's folder. They are recognised by name, so
copies you put on the card later are hidden too, and only at the top of the
start-up card: the same names elsewhere show as usual. Nothing on the card
is marked or moved, so another computer still shows them all, to update
Ninefold or edit `config.txt`.

## The refresh rate (1.7.2)

The Raspberry Pi's firmware chooses the signal to the display, and scales
Ninefold's screen to it. Left alone it takes what the display asks for: for a
4K television that is 4K, and only 30 pictures a second. Desktop Settings >
Refresh rate chooses another:

| Choice | `hdmi_group` | `hdmi_mode` |
|---|---|---|
| Automatic | - | - |
| 60 Hz (1920 x 1080), the one for a television | 1 | 16 |
| 60 Hz (1280 x 720) | 1 | 4 |
| 50 Hz (1920 x 1080) | 1 | 31 |
| 60 Hz (1280 x 1024), for a monitor of that shape | 2 | 35 |

The numbers are from Raspberry Pi's
[config.txt documentation](https://www.raspberrypi.com/documentation/computers/legacy_config_txt.html).
The largest screen size Ninefold offers is 1920 x 1080, so 4K at 60 Hz would show
nothing more; it also needs a faster cable and makes the computer hotter, so it isn't offered.
Beside the pop-up is what the display is really sent now, as the firmware
tells it (`src/drivers/fb.c`, also in `log.txt`).

**It can't leave a black screen.** The new rate starts at the next restart,
and is on trial: Ninefold asks whether the picture looks right, and with no
answer in 30 seconds it puts the old `config.txt` back and restarts. The same
if it is switched off before anybody answered. The old file is
`ninefold/config.before`; the last way out is to take the `hdmi_` lines under
`# The signal to the display` out of `config.txt` on another computer.

`src/ui/hdmitext.h` changes the lines and keeps all others
(`tests/host/test_hdmitext.c`). The emulator has no HDMI signal, so the signal
itself has not been tried on a television here.

## 1280 x 720 (1.7.3)

Screen size has 1280 x 720 too: everything is bigger on a television, and it
is exactly the 720p signal's size. It has fewer lines than 1024 x 768, which
programs' windows were made for, so `app_fit_screen` in `apps/common/app.h`
(and Ninefold Navigator itself) makes a window that is too tall fit as it opens.
Icons on the desktop that were put lower down than the screen now goes are
shown at its edge; their own places are kept for a bigger screen.

## The clock, one Appearance window and smoother windows (1.8)

**The clock** (`src/ui/widget.c`) lies on the desktop, under the icons and the
windows: a clock face, the date, the weather and up to three cities, whose
faces are dark while it is night there. Drag it anywhere. A click opens its
menu: Weather... (the town, as for the Living Desktop; no weather is asked for
until you name one), Hide the Clock, and every time zone Ninefold knows, to
tick or untick. Special > Widgets > Clock and Weather, and Appearance, show and
hide it. Settings: `desktop.clock = on | off`, `desktop.clock.at = "x y"`,
`desktop.clock.cities = "newyork delhi sydney"` or `none`.

**The other widgets** (2.2, `src/ui/cards.c`) lie under the clock, one below
another, until one of them is dragged; then they all stay where they are. Each
is in Special > Widgets, and goes away with the little cross that shows while
the pointer is over it.

| Widget | Shows | A click |
| --- | --- | --- |
| Next in the Diary | the next two things in Daybook, one that has begun until it ends | Daybook, at that day |
| What's Playing | what Jukebox, Earshot or Ninefold Radio is playing | that program; Jukebox if it is quiet |
| How Hungry Edwin Is | minutes since his last fish, and his opinion of them | gives him a fish |
| Notes | the page Note Pad was left at | Note Pad |

The files are read again every four seconds while the desktop is there to be
seen. A program says what it is playing with `apps/common/playing.h`, which is
`NFLeaveFor("*Playing", "title\rwho by", n)`; "\r" when it stops. Settings:
`desktop.widgets = "diary playing edwin notes"` or `none`, `desktop.widget.notes =
"x y"` and so on, `desktop.pet.fed` (seconds since 1904).

**Appearance** has three leaves. *Themes* is as before. *Desktop Pictures*
shows the Living Desktop, the pattern and everything in `ninefold/Desktop
Pictures` as small pictures; a click uses one. Pictures you add there are made
small one at a time while nothing else is going on. The ones that come with
Ninefold are made small beforehand (`make paperviews`). *Text and Windows* has
the system font, smooth text, smooth windows and the clock. Desktop Settings
still has the screen's size, its refresh rate and how a picture is fitted.

**Smooth windows** (`src/ui/zoom.c`): a window grows from what opened it,
shrinks back into it as it closes, and slides as it rolls up. Seven and Black &
White keep the dotted outlines of their day. `desktop.animate = on | off`; `slow`
is twelve times slower, for looking at them.

**The Bin** leaps when it has been emptied.

**Find** lists everything it found (`src/ui/findpanel.c`, at most 400), those
that begin with the text first. Return or a double-click opens one, Show in
Folder selects it in the Files window, and Find Again goes on from there.

**The chime** (`tools/sounds.py`, `ui_start`) is Ninefold's own: a chord that
opens from low to high. The Sound panel turns it off
(`sound.startup = off`). The new alert sounds are Marimba, Bubbles, Cuckoo,
Harp, Typewriter and Owl; all are made by arithmetic, none is a recording.
