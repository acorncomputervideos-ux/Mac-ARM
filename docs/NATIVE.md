# Native applications (milestone 7h)

Ninefold runs applications written for it: C programs compiled for
AArch64 that call the Ninefold Toolbox directly. Two samples come on the
sample card, in its `Applications` folder: **Sketch** (draw with the
mouse) and **Notes** (type notes with TextEdit). Several applications run
at once alongside the Finder, each with its own menu bar and windows.
Later ones are written the same way: Sonar ([NETWORK.md](NETWORK.md))
and Ninefold Navigator ([BROWSER.md](BROWSER.md), the biggest so far). Web
Browser is built as `WebBrowser`, because make doesn't handle spaces in
file names, and goes on the card as `Applications/Ninefold Navigator`.
Mugshot (0.71) puts faces together from parts; see [Mugshot](#mugshot-071)
below.

![Notes, Sketch and the Finder running together](media/ninefold-native-apps.png)

This is not running Mac applications. A classic Mac application is 68k
or PowerPC code; running those needs a CPU engine (milestones 8 and 9).
Native applications are how Ninefold's own programs are written, and they
show that the Toolbox works for programs other than the desktop.

## Provenance

Everything here is original code (MIT licence). The calls an application
makes are the Toolbox calls Ninefold implements: their names, arguments
and behaviour follow Apple's published documentation (*Inside Macintosh:
Macintosh Toolbox Essentials*, *Imaging With QuickDraw*, *Text*, *More
Macintosh Toolbox*). The cooperative model (one application in front,
the others getting time when the front one waits for an event, each with
its own layer of windows and its own menu bar) follows *Inside Macintosh:
Processes*, but the implementation is Ninefold's own. No Apple code,
headers or resources are used. The application format is standard ELF
(System V ELF specification, "ELF for the Arm 64-bit Architecture").

## What an application is

A file of type `APPL`:

* **Data fork**: the program, a position-independent AArch64 ELF image
  (`ET_DYN`) with no interpreter, no shared libraries and only
  `R_AARCH64_RELATIVE` relocations.
* **Resource fork**: its menus (`MENU`, `MBAR`), windows (`WIND`),
  dialogs and alerts (`DITL`, `ALRT`), version (`vers`), icons and bundle
  (`BNDL`, `FREF`, `ICN#`/`icl4`/`icl8`) — the same resources a Mac
  application has. On the FAT32 card it is kept in the AppleDouble
  `._Name` file next to the program, the way macOS stores a Mac file, so
  the Finder shows the application's own icon.

## Writing one

```c
#include "ninefold.h"

int main(void)
{
    SetMenuBar(GetNewMBar(128));
    DrawMenuBar();
    InitCursor();
    WindowPtr w = GetNewCWindow(128, 0, kFirstWindowOfClass);
    for (;;) {
        EventRecord e;
        if (!WaitNextEvent(everyEvent, &e, 30, 0))
            continue;
        /* mouseDown: FindWindow, MenuSelect, DragWindow ...
           updateEvt: BeginUpdate, draw, EndUpdate ... */
    }
}
```

The application does not call `InitGraf`, `InitWindows`, `InitMenus` and
so on: the system is already set up. Returning from `main`, or calling
`ExitToShell`, quits; its windows, menus and resource file are then
closed for it.

Build it with the SDK (`sdk/`): add one line to the `Makefile`

```make
$(eval $(call nf_app,Sketch,apps/sketch/sketch.c,apps/sketch/resources.py))
```

and `make` builds `build/apps/Sketch` and `build/apps/._Sketch`;
`make sdimage` puts them in `Applications` on the sample card. To copy
one to a real card, copy both files (from a Mac, `cp` keeps `._` files
as they are on FAT32). The resources come from a short Python file run
by `tools/mkapp.py`, with the same helpers `tools/mkrom.py` uses for
Ninefold's own resources (see `apps/*/resources.py`).

The pieces:

| File | What it does |
|---|---|
| `sdk/ninefold.h` | the Toolbox headers, plus `memcpy`, `strlen`, `ksnprintf`, `kprintf` (to the serial console) |
| `sdk/crt.c` | `_start`: checks the table the system passes, runs `main`, then `ExitToShell` |
| `sdk/stubs.S` | one 4-instruction stub per call, jumping through the table |
| `sdk/app.mk` | compiler and linker flags, the `nf_app` rule |
| `tools/mkapp.py` | checks the ELF image, writes the program and its `._` file |
| `tools/nfapi.py` | keeps the call list (`src/toolbox/nfapi.h`) |

Applications are compiled with `-fPIE -mgeneral-regs-only`: no floating
point or SIMD registers, because the system does not save them when it
switches between applications (the kernel itself never uses them).

### The call table

An application calls the Toolbox through a table of function pointers the
system hands to `_start`. `src/toolbox/nfapi.h` lists its entries in
order, one per Toolbox call (382 today). **The list only ever grows at
the end**: a call's position is the binary interface, so an application
built today keeps working with later kernels. `_start` refuses to run if
the kernel's table is shorter than the one the application was built
with. `make test` runs `tools/nfapi.py check`, which reports Toolbox calls
not in the list yet; `tools/nfapi.py append` adds them.

Left out of the table: the calls that would reset what every
application shares (`InitGraf`, `InitWindows`, `InitMenus`, `InitZone`,
`SetZone`, opening ports by hand) and the kernel-only ones that take
native paths or structures.

## How applications run

Opening an application in the Finder (double-click, File ▸ Open, or
opening one of its documents) loads it:

1. `src/kernel/elfload.c` checks the image, copies its segments into one
   page-aligned block, zeroes its bss and applies its relocations; the
   instruction cache is then made coherent with what was written.
2. `src/toolbox/process.c` gives it a 256 KB stack, opens its resource
   fork (which joins the resource chain: `GetNewMBar(128)` finds its own
   `MBAR`), brings it to the front with an empty menu bar, and runs it.

**A program that never waits** (0.994). If the program at work has not asked
for an event for a while, `proc_tick`, on the timer interrupt, takes the
processor from it, lets the others and the Finder have their turns, and gives
it back: it is slowed, and they go on. After a few seconds it counts as not
responding (`NFNotResponding`), and it can be ended from outside
(`NFForceQuit`, the Force Quit window). It is only interrupted in its own
code. In a call to the system it is let be until it comes out; if it never
does, Command-Option-Escape ends it after three seconds.

Otherwise all applications run on the desktop thread, **cooperatively**, as on
Mac OS: an application keeps the processor until it asks for an event
(`WaitNextEvent`, `GetNextEvent`, `ModalDialog`, ...). Then
the Finder handles its own events, and any application with an event
waiting, or whose sleep time is up, runs next. An application that asks
for events with a sleep time of zero keeps running for 20 ms at a time
before the others get a turn.

Events go to the process they belong to:

* a click in a window goes to the window's owner, a click on the desktop
  to the Finder, a click in the menu bar to the front process;
* update and activate events go to the window's owner;
* keys and mouse-ups go to the front process. Input queued behind a click
  for another process waits until that process has taken the click, so
  the mouse-up and any keys typed after a click go where the click went.

Clicking another process's window brings that process to the front: its
menu bar comes back, and its windows come forward together, in their
own order, as one layer. `FrontWindow` gives each application its own
front window, so an application only sees and closes its own windows.

### When an application crashes

If an application touches memory that is not there, or runs an undefined
instruction, the exception handler checks where it happened. A fault in
an application (not in the kernel with locks held, and not in another
thread) ends just that application: its windows are closed, its menus
put away, its resource file closed, and the Finder says so:

![The application "Sketch" has unexpectedly quit](media/ninefold-native-crash.png)

The serial console gets the details: the exception, and the program
counter as an offset into the application's image (look it up with
`llvm-objdump -d build/apps/Name.elf`).

## Files

Applications use the File Manager's FSSpec calls (*Inside Macintosh:
Files*): `FSMakeFSSpec`, `FSpCreate`, `FSpOpenDF`, `FSpOpenRF`,
`FSpDelete`, `FSpRename`, `FSpGetFInfo`/`FSpSetFInfo`, `FSRead`,
`FSWrite`, `GetEOF`/`SetEOF`, `GetFPos`/`SetFPos`, `FSClose`, and the
Standard File dialogs `StandardGetFile` and `StandardPutFile`. They are
`src/toolbox/nffiles.c`: thin wrappers that pass native structures
(`FSSpec`, `FInfo`, `StandardFileReply`, declared in
`src/toolbox/nffiles.h`) to the same File Manager 68k programs use. Each
application has its own default directory (its folder) and its own open
files; files it leaves open are closed when it quits. Notes uses these
to open and save `TEXT` files, which 68k programs such as Jotter can
read too.

Since 0.78 there are four more, for programs that walk folders (Jukebox
uses them to find music): `NFGetIndItem(folder, index, &item)` gives the
index-th item of a folder (from 1; `fnfErr` after the last) as an
`NFCatItem` (its FSSpec, whether it is a folder, its data fork's size,
type and creator); `NFPathToSpec` and `NFSpecToPath` turn a Ninefold path
such as `/NINEBOOT/Music` into an FSSpec and back (`fnfErr`, with the
spec made, when only the parent folder exists); and `FSpDirCreate` makes
a folder. `NFMyFile(&spec)` (1.0) gives the program's own file; Tinker copies
itself with it to make applications.

Full-screen programs can call `HideMenuBar` and `ShowMenuBar` (and ask
`IsMenuBarVisible`). The bar is hidden only while that program is in
front, and comes back if it quits with the bar hidden. While it is
hidden, windows may cover the bar's strip, so a window the size of
`GetWMgrPort`'s rectangle fills the whole screen.

## Large files, piece by piece (0.995)

`FSWrite` keeps a file in memory until it is closed: right for documents, not
for a download as large as the card. `src/toolbox/nfstore.h` has another way,
used by Magpie. A *store* is a row of files laid end to end and reached by a
64-bit place in the row. The files get their room on the card at once and are
then read and written anywhere, on a thread of the system's own, while the
program goes on.

| Call | What it does |
|---|---|
| `NFStoreNew`, `NFStoreAddFile`, `NFStoreWantFile`, `NFStoreClose` | A store and its files. An unwanted file is never made; a file with no path is padding |
| `NFStorePrepare` | Makes the files and their folders, or sees that they are there. A file of that name and another size is left alone (`E_EXIST`) |
| `NFStoreWrite`, `NFStoreRead`, `NFStoreHash` | Up to 16 MB at any place. A write may carry the SHA-1 the data should have, and is only done if it has it. `E_AGAIN`: too much is waiting |
| `NFStoreDone` | The next request that is over, with its tag, its error and what it read |
| `NFStoreRoom`, `NFSHA1` | Bytes free on a volume; a SHA-1 |

When a program ends, what it had asked to be written is still written.

## Apple events

An application that sets `isHighLevelEventAware` in its `SIZE` -1
resource takes the required Apple events (R2c), as a Mac application
does (*Inside Macintosh: Interapplication Communication*, chapters 3
to 5): Open Application or Open Documents as its first event, Open
Documents when the Finder opens one of its documents while it runs, and
Quit Application when the Finder shuts down or restarts. They arrive
from `WaitNextEvent` as `kHighLevelEvent`; `AEProcessAppleEvent` calls the
handler installed with `AEInstallEventHandler`, and the reply, with the
handler's error, goes back to the sender. A Quit Application handler
that returns `userCanceledErr` stops the shut down. A handler that needs
to ask the user something calls `AEInteractWithUser` first, which brings
the application to the front.

To read an event there are `AEGetParamDesc`, `AEGetParamPtr`,
`AEGetAttributePtr`, `AECountItems`, `AEGetNthPtr`, `AEPutParamPtr` and
`AEDisposeDesc` (`src/toolbox/nfaevents.c`): wrappers over the Apple
Event Manager's core (`src/toolbox/aem.c`), with `AEDesc` a native
struct of the same two fields. A `typeFSS` item comes back as a native
`FSSpec`.

### Sending Apple events (0.70)

A native application sends Apple events as a Mac application does:
`AECreateDesc` makes the target's address (`typeApplSignature` with its
creator, or `typeProcessSerialNumber` from `GetCurrentProcess` or
`GetFrontProcess`), `AECreateAppleEvent` the event, `AEPutParamPtr`,
`AEPutParamDesc`, `AECreateList`, `AEPutPtr` and `AEPutDesc` its
parameters, and `AESend` sends it:

* `kAENoReply`: it goes, and that is all;
* `kAEQueueReply`: the reply comes later from `WaitNextEvent` as a
  `kHighLevelEvent` (class `kCoreEventClass`, ID `kAEAnswer`);
* `kAEWaitReply`: `AESend` returns with the reply, the other programs
  running meanwhile, or `errAETimeout` after the time-out (in ticks;
  `kAEDefaultTimeout` is about a minute, `kNoTimeOut` for ever), or
  `connectionInvalid` if the other application quits first.

The event can go to another native application, to a 68k or PowerPC one,
to the Finder (`'MACS'`: Open Documents, Print Documents and Move to the
Bin with the `FSSpec`s of its direct object) or to the application
itself (with `kAEWaitReply` its handler runs at once). An unknown target
is `procNotFound`. As on Mac OS `AESend` leaves the event with the
caller, who disposes of it; the receiver sees `keyAddressAttr` as the
sender's process serial number and `keyEventSourceAttr` as
`kAELocalProcess`. A `typeFSS` item put in is a native `FSSpec` and goes
as the 70-byte Mac record. `AEDuplicateDesc` and `AEGetAttributeDesc`
are there too. What is Ninefold's own: the idle and filter procedures of
`AESend` are not called (the others run while it waits), and the send
priority is not used.

**Notes 1.4** used it (the item went in 1.5): File > Send to Courier sent the selection (or the
start of the note) to Courier, the 68k sample, as `'NfCo'`/`'note'`,
waiting for the reply; Courier shows it with the sender's name, and Notes
says whether it was taken, or that Courier isn't running.

![Notes, a native program, has sent a note to Courier, a 68k program](media/ninefold-070-native-aesend.png)

Notes uses them: double-clicking one of its notes in the Finder opens it
in Notes, whether or not Notes is running; and a note with unsaved
changes asks "Save changes to the note ... before closing (quitting)?"
when it is closed, when Notes quits, and when the Finder asks it to quit
for a shut down. Its notes have a document icon of their own (its
bundle's `FREF` for `TEXT`).

Sketch takes Open Application and Quit Application (it keeps no
documents, so it quits without asking). An application without the flag
can't be asked to quit: Shut Down asks the user to quit it by hand
first, as before.

## Drag and drop (0.66)

Native applications take part in drags as 68k and PowerPC programs do
([MAC68K.md](MAC68K.md#drags-between-programs-and-with-the-finder-062)):
the same Drag Manager, with the calls *Inside Macintosh: Drag and Drop*
documents under the same names, arguments and result codes
(`src/toolbox/nfdrag.h`, in `ninefold.h`):

* **Taking drags**: `InstallTrackingHandler` and `InstallReceiveHandler`
  (for one window, or with `NULL` for all the application's windows) and
  their `Remove` calls. The handlers are ordinary C functions. While the
  drag is over a window the tracking handler gets enter handler, enter
  window, in window, leave window and leave handler; when it is dropped,
  the receive handler reads it with `CountDragItems`,
  `GetDragItemReferenceNumber`, `CountDragItemFlavors`, `GetFlavorType`,
  `GetFlavorFlags`, `GetFlavorDataSize` and `GetFlavorData`, and
  `GetDragAttributes`, `GetDragMouse`, `GetDragOrigin`,
  `GetDragModifiers`. `ShowDragHilite`, `HideDragHilite` and
  `UpdateDragHilite` frame the place it would go. Whoever is dragging (the
  application itself, another native, 68k or PowerPC program, or the
  Finder), the handlers run as their own application: its port, resource
  files and heap are current while they do.
* **Dragging**: `NewDrag`, `AddDragItemFlavor`, `SetDragItemFlavorData`,
  `SetDragItemBounds`, then `TrackDrag`, which follows the mouse until the
  button comes up and returns `noErr` if a window (of any program) or
  the Finder took the drag. `WaitMouseMoved` tells a click from the start
  of a drag. The Finder saves a `'TEXT'` item as a text clipping (named
  by a `'clnm'` flavour) and takes `flavorTypeHFS` files (into the Bin
  too, since 0.68);
  `GetDropLocation` then gives its folder as a `'fss '` descriptor.
* From the Finder, a file comes as a `flavorTypeHFS` item: an `HFSFlavor`
  of 80 bytes in Mac (big-endian) order, the file's `FSSpec` at byte 10.
  Its volume reference and folder ID are the ones the native File
  Manager uses, so `FSpOpenDF` opens it.

A native sender gives its data when it adds a flavour, or (since 0.70)
promises it: `AddDragItemFlavor` with data `NULL`, and a send procedure
set with `SetDragSendProc`. When a receiver (a native, 68k or PowerPC
program, or the Finder) asks for the data, the send procedure is called
as the sender, with its own heap and resource files, and gives it with
`SetDragItemFlavorData` (for `flavorTypePromiseHFS`, after making the
file where `GetDropLocation` says). A promise not kept reads as
`cantGetFlavorErr` (`GetFlavorDataSize`: 0). Before 0.70 data `NULL`
was an empty flavour; an empty flavour is now data that is not `NULL`
with size 0. Flavours that a 68k sender promised are asked for when a
native receiver reads them. A handler must not quit its application
while it runs.

**Notes** uses them: text dragged from any program, and text files
dragged from the Finder, go into a note where they are dropped; selected
text dragged out of a note goes to another note, another program's
window, or the Finder as a clipping; dragged within its note, it moves.

![Porter's crate dropped in a note, and the note's text dragged into the Finder as a clipping](media/ninefold-066-native-drags.png)

## Memory

Each native application has a heap of its own (R2): a zone made with
`InitZone` inside one block of the system zone, current whenever the
application runs, as an application heap is on a Mac (*Inside
Macintosh: Memory*). `NewHandle`, `NewPtr` and the Toolbox calls that
allocate for it (windows, regions, TextEdit records, menus) take memory
from it, and so do the resources of its own resource file and of any
resource file it opens. When it quits (or crashes) the Process Manager
disposes of its windows, closes its files and resource files, and frees
the block: whatever the application leaked goes with it.

The heap is 1 MB, or the preferred size of the application's `SIZE`
resource (ID -1) between 128 KB and 8 MB. An application that runs out
gets `memFullErr` from its own heap; it cannot use up the system's.
What the system keeps for every application (the Application menu, the
menu bar's port, the clipboard, resources of the System and ROM files)
is allocated in the system zone. 68k programs still use the system zone;
giving them heaps of their own is R3.

![Eleven applications at once, in the Application menu](media/ninefold-r2-many-apps.png)

## Smooth pictures, and the sticks (2.2.2)

`TickCount` goes by the display: where it can be asked, and shows 30, 60 or
120 pictures a second, a tick begins as a picture does. `WaitNextEvent` with a
sleep of 1 comes back at the next tick, not a sixtieth of a second from when it
was called, so a game that does one step to a tick makes one step to a picture.
Large changes that come one after another, as a game's do, are put on the screen
between two pictures, so that they don't tear (`src/kernel/vblank.c`,
`src/toolbox/eventsrc.c`). With an interlaced mode, or a display that gives no
answer, all goes by the clock as it did.

`NFSticks(stick)` says how far the sticks of the controller used last are
pushed: x and y of the left one, then of the right one, -32767 to 32767.

## Helpers on the other cores (2.2)

A program runs on the first core, with the desktop and everybody else. One
that has a great deal to work out can have up to three helpers, one on each
of the others (`src/toolbox/nfhelp.h`); the [Fleapit](FLEAPIT.md) does.

| Call | |
| --- | --- |
| `NFHelpersStart(step, about, most)` | each helper calls `step(about, which)` over and over: a few thousandths of a second of work, and true if there was any. One program at a time |
| `NFHelpersStop()` | when it returns, none is at work. Done by itself when the program ends |
| `NFHelpers()` | how many there are. One that crashes is gone, and the program goes on without it |
| `NFBorrow(bytes)`, `NFGiveBack(p)` | memory outside the program's heap |
| `NFMicros()` | millionths of a second since it was switched on |
| `NFRest(micros)` | do nothing for so long, while the disk gets on with it |
| `NFStir()` | the screen saver and sleep wait |
| `NFFileSize(path)` | the size of a file, over 2 GB too |

A helper may use floating point and NEON, which nothing on the first core
may, and only its own code, the program's memory and `memcpy` and its
relations: no Toolbox. So keep a helper's code in files of its own.

## Limits, for now

* **No memory protection.** Applications share the kernel's address
  space, as on classic Mac OS. Wild writes into memory that exists (the
  kernel, another application) are not caught; only accesses to unmapped
  addresses and undefined instructions are.
* **One resource chain.** An application's resource file sits on the
  chain while it is current, above the System and ROM resources.
* **No floating point** in applications (see above), but for their helpers.
* At most 15 applications at once (native and 68k together).

## Tests

* `tests/host/test_nfaevents.c` (R2c) runs the native Apple event calls
  on the host with the real Apple Event Manager core and stand-ins for
  the Process Manager and File Manager: Open Application, Open Documents
  read back as a native `FSSpec`, Quit Application answered with
  `errAEEventNotHandled` and with a handler's `userCanceledErr`,
  wildcard handlers, the bounded queue, and every handle disposed of;
  since 0.70 also sending: the copy that goes (its parameters, a native
  `FSSpec` as the Mac record, the sender's address and source), the
  waited-for reply, a time-out, a target that quits, a queued reply, an
  unknown target, events to itself, and bad modes.
* `tests/host/test_mac68k.c` (0.66) runs the native drag calls on the
  host with the real Drag Manager: the test acts as a native program
  with a window beside two 68k Porters and a stand-in Finder. Porter's
  crate goes into its window (five tracking messages, the drag hilite,
  the data read, a promised flavour asked of Porter as Porter, every
  handler run as its own program), its own drags go into Porter's Dock
  (since 0.70 with a promised flavour, which Porter asks for and the
  test's send procedure keeps, run as the native program)
  and to the Finder as a clipping with a `'fss '` drop location, a drop
  nowhere gives `dragNotAcceptedErr`, and its handlers and drags go when
  it ends.
* In QEMU (0.66): Porter's crate dropped in a note, the note's text
  dragged to the Finder (a clipping), and that clipping dragged from the
  Finder back into the note.
* In QEMU (0.70): Notes' File > Send to Courier with Courier not running
  ("Courier isn't running"), then with Courier open: Courier shows "Note
  from Notes: ..." and Notes says "Courier took the note.".
* `make test` builds Sketch and runs `tests/host/test_elfload.c`: the
  real loader loads `build/apps/Sketch.elf` on the host; every relocation
  is checked against the file's own relocation section (read
  independently), the text and bss are checked, and 15 kinds of damaged
  or unsuitable file are refused for the right reason (truncated, wrong
  machine, big-endian, fixed address, interpreter, shared library, RELR,
  symbol relocations, relocations out of bounds, ...).
* In QEMU (`make run`): open the card, `Applications`, and Sketch and
  Notes. Checked by hand for this milestone: drawing, the menus, About
  boxes, New/Close/Quit, typing, switching between the Finder and two
  applications by clicking, quitting with the Finder's windows left
  alone, and a deliberate bad pointer ending only the application, which
  then opens again.

## Mugshot (0.71)

![Mugshot with a face put together from the kit sheet's parts](media/ninefold-071-mugshot.png)

Mugshot puts a face together from parts, the way police e-fit kits and
the face-kit programs of the black-and-white Mac years did. Its parts are
pencil drawings cut from a face-kit sheet supplied for Ninefold
(`apps/mugshot/kit.png`). The sheet has 6 face shapes, 8 hair styles, 12
eyes, 12 eyebrows, 10 noses, 8 mouths, 4 ears, 8 kinds of facial hair
(moustaches, a goatee, a full beard, mutton chops), 6 pairs of glasses and
9 extra features (forehead lines, freckles, a mole, scars, crow's feet, a
plaster, a black eye, bags under the eyes).

`tools/mugkit.py` cuts each part from its box on the sheet and takes the
paper away. It scales the part to fit one head and dithers it to one bit
with Atkinson's dither. Most parts also get a mask, so a haircut covers
the top of the head under it. An eye or eyebrow is drawn once on the
sheet, so it is mirrored for the other side. The sheet's face shapes
have little ears and a short haircut of their own; the tool cuts them
off, draws the cheek line and a bare crown in their place, so the face
shows only the Ears and Hair parts (Hair None is a bald man). A haircut
thins out at the bottom, so its sideburns fade into the face. The
parts go into the program as `'MGPT'` resources from
`apps/mugshot/parts.dat`; the build doesn't run the tool, which needs
numpy and Pillow. Mugshot lays the
parts over a police height chart in a one-bit picture, CopyBits puts the
picture in the window, and the face holds up a board with a case number.

How to use it:
- To choose a part, click its name in the panel, or click that part of
  the face. A second click on the face gives the next style.
- The arrows go through a part's styles.
- Up and Down move the part (Face > Put Part Back puts it back).
- Random, or the space bar, makes a whole new face.
- Hair, facial hair, glasses and extras can be None.
- From the keyboard: the up and down arrows choose the part, and left
  and right change its style. With Shift, up and down move the part.

Faces are saved as Mugshot documents (type `MUGS`, creator `NfMg`). A
document is the style and position of each part and the case number,
28 bytes in all. Double-clicking one in the Finder opens it in Mugshot.

## Waddlers (0.75)

Waddlers is a game of Ninefold's own, of the kind where you steer
walkers by giving them jobs. Little builders in yellow hard hats and
blue overalls drop from a wooden hatch, one after another, and walk:
they climb steps of up to six pixels, turn at walls and step off edges.
A fall of more than about sixty pixels is the end of them. The hut with
the lit door is home. Each level says how many walkers come and how many
must get home, and gives a few jobs to hand out:

| Job | Key | What it does |
|---|---|---|
| Brolly | 1 | opens an umbrella when they fall, so they float down safely |
| Stopper | 2 | stands with arms out; the others turn round at them |
| Builder | 3 | lays a stair of twelve bricks, up and ahead |
| Tunneller | 4 | digs straight ahead through earth or bricks |
| Digger | 5 | digs straight down |

The best number got home on each level is kept in a small file beside the game,
*Waddlers Scores*, and shown on the level's opening card.

Pick a job (its button, or its key), then click a walker. Rock can't be
dug: a Tunneller or Digger who hits it stops. There are six levels
(First Steps, Mind the Gap, Underground, Wall to Wall, Long Drop, Odd
Jobs), chosen from the Level menu or with Command-1 to Command-6; after
a level, a click goes on to the next one, or tries again. The Game menu
pauses (P, or the space bar), restarts a level, changes how fast walkers
come (+ and -) and sends everyone out at once.

The field is a 320 x 160 grid of materials (air, earth, rock, brick),
drawn at twice the size. Each frame the program writes the field and
the walkers into a 32-bit PixMap from `NewPixMap32`, and `CopyBits`
scales it into the window; the panel below is drawn with QuickDraw only
when what it shows changes. The game steps 15 times a second. Its
sounds are square-wave notes from the Sound Manager. The walkers, levels,
pictures and names are all original (`apps/waddlers`).

## Jukebox (0.78)

Jukebox plays MP3 files and internet radio, with a library, playlists,
search and visuals that move with the music. It has its own page:
[MUSIC.md](MUSIC.md). It shows a few things a native program can do: a
Sound Manager channel fed with double buffers from the sound callback
(`SndSetNativeCallBack`), TCP streaming with nfnet calls from the main
loop and the callback, a 640×400 32-bit PixMap drawn by integer code and
scaled to the screen with `CopyBits`, full screen with `HideMenuBar`, and
the Finder's Open Documents event for MP3, `.pls` and `.m3u` files.

## The shared toolkit, Patience and Parrot (0.80)

`apps/common` holds what Ninefold's newer programs share:

- `canvas.h` paints smooth shapes (paths of lines, curves and arcs,
  filled with a gradient, sixteen samples a pixel row), pictures and text
  in a 32-bit picture made by `NFNewGWorld`, all with integers.
- `app.h` is the event loop: a window with a canvas, `tick` so many times
  a second, `draw` when `app_dirty` is set, menus, buttons, sounds and
  preferences.
- `appres.py` makes the usual resources: menus, the window, the About box,
  icons and `'snd '`s.

**Patience** (`apps/patience`) is the traditional card game (Klondike).
Double-click a card to send it to its suit's pile, press H for a hint or
the space bar for the next card. Game has Turn One or Three Cards, Send
Cards Home and Same Cards Again; Edit > Undo goes back as far as 400
moves; Cards has five backs. The cards are drawn by code when the program
starts (`cards.h`), the kings, queens and jacks too.

**Parrot** (`apps/parrot`) says what you type: see [SPEECH.md](SPEECH.md).

## Lightbox, Daybook, Gauges and Unpacker (0.81)

Four programs on the shared toolkit, and the services of the system they
use (`src/toolbox/nfsys.h`), which any native program can call.

**Lightbox** (`apps/lightbox`) opens a picture and, along the bottom,
the others in its folder. It reads PNG, JPEG, BMP, GIF and (since 2.1)
WebP and SVG, and moving ones move. Double-click for the real size, drag to move about, and
Return starts a slideshow, five seconds each: since 1.8 the pictures
melt into each other and drift, Space waits, the arrows go on and back, and
View > Shuffle the Slideshow mixes them. The Finder opens pictures
with it. `NFOpenPicture` decodes a file, `NFCopyPicture` draws any part
of it at any size and turn, and `NFUseAsDesktopPicture` does what it
says. The GIF reader (`src/gfx/gif.c`) is written from the published
GIF89a format; `tests/host/test_gif.c` compares its frames with Pillow's.

**Daybook** (`apps/daybook`) shows a month and the chosen day. Its file
is text, an event on each line (`src/toolbox/agenda.h`):

    2026-12-25 09:30 0060 yearly 0015 3 The words

that is: the day, the time (`--:--` for all day), the minutes it lasts,
how it repeats (`once daily weekly monthly yearly weekdays`), the minutes
before at which to remind (`none` for not), a colour 0 to 5, and the
words. After changing the file a program calls `NFRemindersChanged`.

**Gauges** (`apps/gauges`; since 0.994 it marks a program that does not respond, and can force it to quit) draws two minutes of each core's load, the
memory for programs, the network and the temperature, once a second, and
lists what is running. Programs share the first core by taking turns, so
a program's figure is its share of that core, measured by the clock from
when it is given its turn to when it gives it up. The figures come from
`NFGetSystemStats` and `NFGetTasks`.

`NFTakeWheel(&window)` (1.0) says how many notches the mouse's wheel has turned
over a window of the program since the last call, above 0 down the page. The first
call says that the program knows wheels; without it the wheel works the arrows of
the window's scroll bar. `NFMyFile(&spec)` (1.0) is the program's own file,
`NFSystemVersion` (1.2) says which Ninefold is running, `NFPostArrived(letters)`
(1.4) has Edwin the cat bring new mail, and a click on him opens the program,
`NFOpenInFinder(&spec)` opens a file as a double-click would, and
`NFRumble(strong, weak, ms)` (1.8.11; 0 to 255 each) shakes the controller in use. The
`NFPackage` calls are the [Installer](INSTALLER.md)'s.

**Unpacker** (`apps/unpacker`) unpacks a `.zip` into a folder beside it.
A thread of the system does the work (`NFUnzip`), so other programs go
on. Names that try to climb out of that folder are refused, checksums are
checked, and the hidden Mac parts that macOS puts in archives go back
with their files. Encrypted archives and methods other than stored and
deflated are reported, not unpacked.

## Night Fair, Nine Greens, Lost Cluster and Tin Cans (0.82)

**Night Fair** (`apps/nightfair`) is a pinball table: Z and / (or the
arrows) are the flippers. Since 2.0 it is drawn as a home computer of 1990
would have: 320 dots across, 32 colours of 4,096 with one of them changed on
every line for the sky, and shown at twice the size (`pix.h`, `paint.h`;
`nightfair_look` draws every state of it on a PC). **Nine Greens** (`apps/ninegreens`) is nine holes
of miniature golf for one to four players: pull back from the ball and let
go; Practice (⌘1 to ⌘9) plays one hole. Both roll the ball with
`apps/common/phys.h`, in whole numbers. `test_pinball` and `test_golf` play
them on a PC.

**Lost Cluster** (`apps/lostcluster`) is a mystery told in words, set inside
an old computer. Type what you would like to do; it has a map, ink pictures,
hints, Read Aloud, and Keep This Place. `test_story` plays it to the end and
then types 160,000 odd commands at it.

**Tin Cans** is an instant messenger with AI friends: [TINCANS.md](TINCANS.md).

**Letterbox** is electronic mail: [LETTERBOX.md](LETTERBOX.md). It brought
`NetTLSStart` and `NFClockUTC()`, the time in UTC (seconds since 1970) or 0
while nobody has told the machine what it is.
Any program can make a secure connection as it does, with the `NetTLS...`
calls: [TLS.md](TLS.md).

## Knick-Knacks (1.5)

**Knick-Knacks** (`apps/knickknacks`, 1.5) is a shelf with three toys. The
lava lamp's wax is warmed at the foot, rises, cools and sinks; a click on it
changes its colour, and its switch is on its foot. The snow globe is picked up
and shaken with the mouse, and the key in its side winds a music box that plays
"Silent Night" (Franz Gruber, 1818; this setting is ours). The five steel balls
hand their speed on, so as many fly off as were let go: drag one, or press 1 to
4. Dim the Lights leaves the room to the lamp. `toys.h` moves them,
`shelf.h` draws them, and `tests/host/test_knickknacks.c` plays with them.

## Edwin's Night Out (1.5)

**Edwin's Night Out** (`apps/nightout`) is a platform game: a magpie has
Edwin's bell, and he goes after it over the rooftops, the market, the river,
the snow and up the great clock, fifteen levels in all. The arrows (or WASD)
prowl and climb, Space jumps (longer is higher), X or Shift pounces, on the
ground or in the air; Down and Space drops through a plank. Washing lines and
awnings are springs, loose slates fall, dogs see stars when landed on, and
hedgehogs are for jumping over. Three bells are hidden in each level.

`play.h` is what happens, in whole numbers and with no pictures: one moment
of a level is a small `struct world`, so `tests/host/test_nightout.c` can keep
tens of thousands of them and find its own way through every level, to each
fish and bell, without losing a life. `levels.py` builds the levels a house at
a time, `art.py` draws everything (and writes `art.gen.h`), `music.py` has the
seven tunes, `draw.h` puts the 384 x 240 screen together and `night.h` goes
from the title to the last bell. All of it is original.

## Quiz Night

**Quiz Night** (`apps/quiznight`) is a general knowledge quiz round a board, for
two to four at one computer; any chair can have a computer's player in it (easy,
clever or genius). The board, the rules, the questions and the pictures are ours.

The board is a ring of thirty squares: six sorts of question, four squares each,
and six others. Roll, choose which way round to go, and answer. A right answer
wins that sort's badge and another go, three at most. *Choose* lets you pick the
sort; *All play* is for everybody, and whoever presses their buzzer first (Q, P, Z
or M) answers; *Edwin* does as he likes. With all six badges (or any four, in the
short game), one last question wins the night.

`questions.txt` has 1,379 questions, about 230 of each sort, a line each (250 of
them, the hard ones, came with 1.1):
the question, the right answer and three wrong ones, which the program shuffles.
`resources.py` stops the build at a line that is wrong (an answer missing or
there twice, a question there twice, something too long). None is asked again,
even in another game, until its whole sort has been. `rules.h` plays without a
window or a clock of its own. In 2.0 `art.py` paints it all dot by dot (the pub, the
four regulars, the board and the die) for a screen of 384 x 240, which `table.h`
draws on with `apps/common/small.h`; `tests/host/test_quiznight.c`
plays 240 games between the computer's players and then presses anything at all.

## Edwin's Night Out 3D (1.8.2)

**Edwin's Night Out 3D** (`apps/nightout3d`) is the platform game again with a town that
goes all the way round: ten places over the rooftops, seen from behind the cat, each with
three bells hidden off the way. The magpie waits a roof or two ahead, which is how you
know where to go.

`world.h` has the rules, in whole numbers, 4096 to a pace: boxes that swing, turn, spring,
crack, freeze or have ivy on them, what lies about and who is in the way. `levels.py`
writes the places down a hop at a time and knows how far a cat can jump. `scene.h` builds
the town out of flat faces with the lamplight already on them, and draws the sky, the
animals and what follows Edwin about. `apps/common/solid.h` is the 3D it shares with Paper
Wings: triangles through `NF3DDraw`, or by the processor where there is no 3D chip. The
sounds and the band are the first game's. `tests/host/test_nightout3d.c` plays every
level to the end, goes out to every bell and every fish and back, jumps on the spot on
every roof, looks at each place as a player would, and then opens three thousand broken
levels.

## Engaged Tone

**Engaged Tone** (`apps/engaged`) pretends to dial up the internet of 1997. Nothing in
it is real, it never touches the network and no number is ever rung: PigeonNet, its
pages and the people in its chat room are all in the program, and so is every word they
say. The names in its "Connect to" menu are only names; it has nothing to do with the
companies that had them.

1.1 is a dialler of the days of System 7 and Mac OS 8: who to connect to, a name, a
password, a number and a modem to choose, a light for each way, the modem's own words
underneath, and redialling when it is engaged. Then "Open Browser" has the window
bigger, with grey pages, blue links and everything. Of the password it keeps only how
long it is.

`line.h` is the telephone line: the tone, the dialling, engaged or not (always, the
first time), the screeching, the meter, and somebody downstairs who picks up the phone.
`pages.h` is the internet, a dozen pages in a small language of one letter a line.
`web.h` has the rules of the browser and the bill, and `look.h` draws it all; pages
arrive by the byte at the modem's speed, and pictures in four passes, first in lumps.
The noises are made from their proper frequencies in `resources.py`, and the addresses
all end in .example. `tests/host/test_engaged.c` follows every link, loads every page at
two speeds, checks the bill and the redialling, and then presses anything at all.

## Slime and Punishment (1.8.1)

**Slime and Punishment** (`apps/slime`) is a game of turns: two to four teams of
snails, each a person or the computer (easy, clever or crafty), lob things at one
another over ground that falls to bits. Five places, fourteen weapons, wind, water
that nobody survives, parcels that fall from the sky, and a gravestone for each of the fallen.

`snails.h` has the rules: the ground is a picture of what is solid, and everything
moves in whole numbers, so that a game can be played again from its seed. It draws
nothing and needs no window. The computer's snails try shots on the real rules, a
few each step, and then miss on purpose, by as much as their cleverness allows.
`game.h` draws it on 384 x 240, `art.py` paints it dot by dot, `music.py` has three
tunes. `tests/host/test_slime.c` plays whole matches and presses anything at all.

## New Balls Please (1.8.1)

**New Balls Please** (`apps/tennis`) is tennis for two people, or for one and the
computer (four strengths), or a cup of seven matches with Edwin in the last. Eight
players, each good at something else, and five courts on which the ball bounces
differently. The scoring is the real thing: deuce, tie-breaks, lets, double faults.

Run to the ring, where the ball will come down, and swing as it gets there: early
goes one way, late the other, and the direction held adds to it. The first player
has the arrows, Space, / and . and the second W A S D, F, G and H. The rules
(`tennis.h`) work in whole 256ths of a centimetre; a sliced ball
stays low, and the net sometimes lets one over. The crowd's heads follow the ball,
and there is no music during play. `tests/host/test_tennis.c` checks the scoring
point by point, plays the computer's players against one another, and looks at how
often each sort of point comes up.

## Pocket Post

**Pocket Post** (`apps/pocketpost`) sends photos, files and words to a phone and
takes them from it: the phone's camera reads a square code, and a page opens.
[POCKETPOST.md](POCKETPOST.md) says how, and who can get in.

## Over the Fence (2.0)

**Over the Fence** (`apps/fence`) is a street of the other Ninefolds on the same
network: talk, hand files over, and play tennis, Square Go, the racing or chess
together, each on their own computer. [FENCE.md](FENCE.md) says how, and how a
game of yours can join in with `apps/common/together.h`.

What it needed from the system any program can use (`src/toolbox/nfsys.h`):

| | |
|---|---|
| `NFTell(title, words)` | a card slides up with a few words, for news while another program is in front |
| `NFRandomBytes(to, n)` | bytes nobody can guess, or false if there are none to be had yet |
| `NFLeaveFor(program, note, n)`, `NFTakeLeft(to, cap)` | a note of up to 512 bytes for another program, which can take it once, within two minutes |
| `playing_say(title, by)` in `apps/common/playing.h` (2.2) | what this program is playing, for the widget on the desktop; "" when nothing is |
| `NFStartWithComputer(on)`, `NFStartsWithComputer()`, `NFCameWithComputer()` | opening with the computer |
| `NFHide()` | out of sight, still running |

## The Games Room (2.0)

**Games Room** (`apps/gamesroom`) is a shelf of every game on the computer for the
whole screen, worked with a controller or the arrows; with trophies and best scores
([GAMESROOM.md](GAMESROOM.md)). A game joins in with `apps/common/trophies.h`.

## Square Go

**Square Go** (`apps/squarego`) is a fighting game for two people, or for one and
the computer (four strengths). Eight people of Fife, one of whom is a cat, settle
sixteen different arguments from the Glen to the harbour wall in Anstruther. What
is lost is not blood but Dignity. The Kingdom Tour is the other seven in a row,
Edwin last, with an ending for each fighter.

Four buttons: light, heavy, Special and huff. Light leads to heavy and heavy to a
Special when they land; back guards, back and down guards low; forward and light,
close to, throws somebody who only guards. The Huff fills with blows given and
taken, and full, it is let out. On the left, W A S D and F, G, H, J; on the right,
the arrows and M (or Space), comma, full stop and /; alone, either; or a
controller each.

`fight.h` has the rules, in whole 256ths of a dot, and can be played again from
its seed. `fighters.py` draws each fighter as a jointed puppet, 52 ways, and writes
down where the fist or the handbag is, so a blow lands where the picture has it.
The computer's players press the same buttons as anybody. `tests/host/test_squarego.c`
tries every move against one who stands, guards high and guards low, looks for
runs of blows that never let go, and plays 168 matches to see that all eight have
a fair chance.

## VECTOR: Beyond the Grid

The 3D platform adventure (`apps/vector`) has a page to itself: [VECTOR.md](VECTOR.md).

## Skirting Board Grand Prix (1.5)

**Skirting Board Grand Prix** (`apps/skirting`) races six of eight very small
cars round the kitchen table, a desk, a bedroom floor and the garden path:
eight tracks, for a cup, one at a time, against the clock (with a ghost of
the best lap) or with two people at one keyboard. Up goes, Down stops, Left
and Right steer, and Space uses whatever was in the last parcel. With two,
the left half of the screen is WASD and Q, the right half the arrows and
Return.

`tracks.py` has the tracks: a list of points to go through, what lies about,
what is spilt and what moves. It paints each one whole, with a second picture
that says what every dot is to drive on (road, carpet, jam, thin air...), and
packs both. `race.h` is the race, in whole numbers and with no pictures;
`art.py` draws the cars, already turned to each of 32 directions; `game.h`
has the screens; `music.py` six tunes and one turn of an engine, which the
program plays at whatever note the speed asks for.

`tests/host/test_skirting.c` races every track at every speed, looks along
the whole way for holes, tries each puddle, ramp, parcel and paw, and then
plays the game from the title to the cup. All of it is original. Edwin's
Night Out shares its small screen (`apps/common/small.h`) and its pen
(`apps/common/pen.py`).

## Paper Wings (0.92)

**Paper Wings** (`apps/paperwings`) is a game in three dimensions: a paper
plane, four worlds (Paper Island, Red Canyon, Snow Peaks, Night Harbour), a
course of gold rings in each, and medals for a good time. The arrows (or
WASD, or the mouse: Options) steer; Space is a puff of wind; diving makes
speed and climbing spends it; stars take a second off; warm air lifts. V
looks from the plane's nose, M hides the map, P waits, F or ⌘F is full
screen, and ⌘J is flying with no clock.

`fly.h` is all of it but the window: the worlds are grown from numbers, not
stored, and drawn as flat-shaded triangles with a depth buffer, in whole numbers (native programs
have no floating point). Since 0.93 the Pi's 3D chip draws them, with smooth
edges, when its driver is running ([3D.md](3D.md)); otherwise, or with
Options > Use the 3D Chip off, the processor does. The game keeps time by the clock, so a slow
picture never slows the plane until it falls below ten a second. `test_fly`
flies every course to its end with the game's own pilot, checks the steering
and that nothing is drawn outside the picture, then throws the stick about.

## Windows of any size, and the whole screen (1.6)

A program on `app.h` has a corner to drag, a zoom box and a Window menu (Full
Screen, As Big as Fits, Normal Size) without doing anything. `fit` in its
`struct app` says what another size means:

| `fit` | What happens | Who |
|---|---|---|
| `FIT_SCALE` (usual) | the same picture, enlarged with its shape kept | the games, Shoebox, Oompah, Knick-Knacks |
| `FIT_FLOW` | a new canvas of the window's size; `a->w` and `a->h` change, then `resized` is called; not smaller than `minw` x `minh` | Foolscap, Ledger, Letterbox, Paintbox, Galley, Lightbox, Tinker, Party Line, Paper Round, Earshot, Fleapit, Tin Cans, Daybook, Gauges, Installer, Corner Shop, Magpie, Flipside |
| `FIT_FIXED` | one size (and `grow=False` in `resources.py`) | Unpacker, Parrot, Stuck |

Whatever the size, a `FIT_SCALE` program draws and is clicked in the
coordinates of its own picture: `app.h` puts its own `GetMouse`, `GlobalToLocal`
and `LocalToGlobal` in the place of the Toolbox's. Command-F is Full Screen unless
the program has that key already (Shoebox: Find; use the menu). On the whole
screen the menu bar comes when the pointer is at the very top. A game with a
full screen of its own (`own_full`: Paper Wings, the cue games, Skirting Board
Grand Prix, Edwin's Night Out, Doom) keeps it. A program with an event loop
of its own can use `apps/common/grow.h`, as Notes and Sketch do. Mugshot, Sonar and
the desk accessories other than Stickies stay one size.

In Patience, Send Cards Home moved from Command-F to Command-E.

`app_go_full` in `apps/common/app.h` can now be told the widest picture a
program wants (`app_full_max`); a wider screen gets it enlarged.

## Triangles by the 3D chip (0.93)

`NF3DDraw` has the Pi's 3D chip draw a list of coloured triangles over a
program's picture: [3D.md](3D.md). `NF3DAvailable()` says whether it can.

## Ledger (0.94)

**Ledger** (`apps/ledger`) is a spreadsheet: [LEDGER.md](LEDGER.md).
`sheet.h` holds the cells and works the formulas out without the Toolbox, so
`test_ledger` runs it on a PC. Its numbers are whole millionths in 64 bits.

## Tinker (1.0)

**Tinker** (`apps/tinker`) makes native applications on Ninefold itself, from a
drawn window and a small language: [TINKER.md](TINKER.md). This SDK is for
programs that need everything; Tinker needs no other computer.

## Shoebox (0.83)

**Shoebox** (`apps/shoebox`) makes boxes of cards that do things:
[SHOEBOX.md](SHOEBOX.md). `core.c` and `script.c` know nothing of the
Toolbox, so `test_shoebox` runs them on a PC.

## Foolscap, and printing (0.95)

**Foolscap** (`apps/foolscap`) is a word processor: [FOOLSCAP.md](FOOLSCAP.md).
`doc.h` is the document, with nothing of the Toolbox in it.

Any native program can print. `NFPrintOpen(w, h)` begins with a sheet's size
in points (A4 is 595 by 842), `NFPrintPage(pic)` adds a page that
`OpenPicture` recorded, and `NFPrintClose(title, fileName)` writes a PDF to
Printouts, or with no title throws the pages away. One program prints at a
time.

## Death Keeps Time (0.993)

**Death Keeps Time** (`apps/tessel`) is an adventure game: [TESSEL.md](TESSEL.md).
It shows how to keep music going behind a program: an 'snd ' sampled header
whose loop is the whole tune, `soundCmd` and `freqCmd` on a channel of its own,
and `volumeCmd` to bring it down while somebody speaks.

**Death Takes the Sleeper** (`apps/sleeper`) is the second case, played by the
same program: [SLEEPER.md](SLEEPER.md).

## Dunfermline Manager (0.992)

**Dunfermline Manager** (`apps/dunfermline`) is a football manager's game:
[DUNFERMLINE.md](DUNFERMLINE.md). It keeps its data in text files, packed into
two resources when Ninefold is built, and draws every dot of its window itself.

## Nimby (0.991)

**Nimby** (`apps/nimby`) is a city builder: [NIMBY.md](NIMBY.md). It is an
example of a game that keeps its rules, its drawing and its window apart, so
that the first two can be tested on a PC.

## Oompah (0.99)

**Oompah** (`apps/oompah`) makes music: [OOMPAH.md](OOMPAH.md). It is an
example of sound made as it is heard, through the Sound Manager's double
buffers, with what is on screen kept to the moment that reaches the speaker.

## Galley (0.96)

**Galley** (`apps/galley`) shows PDF files: [GALLEY.md](GALLEY.md). Three
headers do the work, with nothing of the Toolbox in them: `outline.h` fills
shapes and reads outline fonts, `pdf.h` reads the file, `page.h` draws a page.

## Spelling (0.97)

Any native program can ask whether a word is spelt right, and for others like
it: [SPELLING.md](SPELLING.md).

## Paper Round (1.4)

**Paper Round** (`apps/paperround`) reads the news: [PAPERROUND.md](PAPERROUND.md).
It is an example of a program that borrows Ninefold Navigator's engine to lay out
pages in a window of its own, and that asks the browser to open an address: it
writes a small page that sends its reader on (`<meta http-equiv="refresh">`)
and opens it with `NFOpenInFinder`.
