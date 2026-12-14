# Native applications (milestone 7h)

Ninefold runs applications written for it: C programs compiled for
AArch64 that call the Ninefold Toolbox directly. Two samples come on the
sample card, in its `Applications` folder: **Sketch** (draw with the
mouse) and **Notes** (type notes with TextEdit). Several applications run
at once alongside the Finder, each with its own menu bar and windows.
Later ones are written the same way: Sonar ([NETWORK.md](NETWORK.md))
and Web Browser ([BROWSER.md](BROWSER.md), the biggest so far). Web
Browser is built as `WebBrowser`, because make doesn't handle spaces in
file names, and goes on the card as `Applications/Web Browser`.
Ninefold's everyday programs (Calculator, Clock, Paint, Note Pad and
Console) are native applications too: see [APPS.md](APPS.md).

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

All applications run on the desktop thread, **cooperatively**, as on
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
`FSSpec`. Sending Apple events from native applications is not here yet.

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

## Limits, for now

* **No memory protection.** Applications share the kernel's address
  space, as on classic Mac OS. Wild writes into memory that exists (the
  kernel, another application) are not caught; only accesses to unmapped
  addresses and undefined instructions are.
* **One resource chain.** An application's resource file sits on the
  chain while it is current, above the System and ROM resources.
* **No floating point** in applications (see above).
* At most 15 applications at once (native and 68k together).

## Tests

* `tests/host/test_nfaevents.c` (R2c) runs the native Apple event calls
  on the host with the real Apple Event Manager core and stand-ins for
  the Process Manager and File Manager: Open Application, Open Documents
  read back as a native `FSSpec`, Quit Application answered with
  `errAEEventNotHandled` and with a handler's `userCanceledErr`,
  wildcard handlers, the bounded queue, and every handle disposed of.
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
