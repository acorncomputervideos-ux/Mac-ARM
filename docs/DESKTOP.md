# The desktop's extras

Small things that make Ninefold's desktop feel like a lived-in Mac:
Apple menu items, and (as they arrive) the Finder's Find, aliases, labels
and the rest. Everything here is original code written for Ninefold.
None of it is Apple's code, and none of it copies Apple's artwork. The
ideas are the familiar ones of the classic Mac desktop; the look, the
code and the files are Ninefold's own.

## Apple menu items

The card has a folder `ninefold/Apple Menu Items`. Every program in it
is listed at the bottom of the Apple menu, under a line, sorted by name.
That holds in the Finder and in every program, native or 68k:

* The Finder adds them to its own Apple menu at start-up
  (`src/ui/desktop.c`).
* A native program gets them when it calls `SetMenuBar`
  (`nf_SetMenuBar` in `src/toolbox/process.c`).
* A 68k program sees them where the Desk Manager lists desk accessories
  (`src/mac68k/deskmgr.inc`). Choosing one goes through `OpenDeskAcc`.

The list itself is kept in `src/toolbox/applemenu.c`. Choosing an item
asks the Finder to open that program (`proc_request_open`). Only the
Finder starts programs, so a program that wants another one started
leaves the request in a queue, and the Finder takes it from the queue
on its next turn round its event loop. Drop any program, or an alias to
one, into the folder and it appears in the menu the next time a menu
bar is set up.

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

## Aliases

File > Make Alias (Command-M) makes "<name> alias" beside each selected
item in a Files window. Opening an alias opens its original: a folder,
a program or a document. Aliases can go anywhere, including the Desktop
Folder and Apple Menu Items, where an alias to a program puts that
program in the Apple menu. An alias's icon is its original's, with a
small arrow in the bottom left corner. If the original has gone, the
window's status line says so.

The format is Ninefold's own, not the Alias Manager's `'alis'` record.
An alias is a small file with Finder type `'NfAl'` and creator `'NfFn'`.
Its data fork holds the line `Ninefold alias`, then the full path of
its original. It finds the original by that path only, so moving or
renaming the original breaks the alias. An alias that leads to another
alias is followed, up to four steps. See `files_alias_target` in
`src/ui/files.c`.

## Find and Find Again

File > Find… (Command-F) asks for some text. It then shows the first
item whose name contains that text, in any letter case: it opens the
item's folder in the Files window and selects the item. Find Again
(Command-G) goes on to the next match, through every mounted volume,
and starts from the beginning again after the last one.

The search skips hidden items and names that start with a dot, so it
also skips the Bin. It goes at most 14 folders deep and looks at no more
than 30,000 items each time.

This follows how the early Finders found files, one at a time. A window
listing every match would be a further step.
