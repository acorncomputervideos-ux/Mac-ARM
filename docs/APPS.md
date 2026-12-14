# Ninefold's own applications

Ninefold comes with a small suite of everyday programs. Each one is a
native Ninefold application ([NATIVE.md](NATIVE.md)): its own program in
the `Applications` folder of the sample card, with its own menu bar, the
standard Open and Save dialogs, and the required Apple events (the Finder
can open its documents and ask it to quit at Shut Down). Double-click one
in the Finder to start it; several run at once.

![Paint, the Calculator, Note Pad and the Clock running together](media/ninefold-apps.png)

| Application | What it does | Where it keeps things |
|---|---|---|
| **Calculator** | Four functions, percent, plus/minus and a memory (MC, MR, M-, M+). A large display that shrinks its type to fit, with the sum just worked out above it. Type on the keyboard or click: digits, `+ - x / = %`, Return or Enter for `=`, Escape or C to clear, Delete to rub out, M to add to the memory, R to recall it. Edit ▸ Copy copies the display; Paste enters the number on the scrap. | Exact decimal arithmetic (a 64-bit mantissa and a power of ten), so 0.1 + 0.2 = 0.3. |
| **Clock** | An analog face (drawn offscreen, so it doesn't flicker), the time and date, and an alarm: tick Alarm and set it with Hour and Min (Shift goes back). The alarm's own gold hand shows on the face. When it comes, the Clock beeps, comes forward and says so. Clock ▸ Second Hand and 24-Hour Time; Edit ▸ Copy copies the time and date. | `Clock Preferences` in the `ninefold` folder. The alarm rings while the Clock is open. |
| **Paint** | Pencil, brush, eraser, paint bucket, line, spray can, rectangle and oval (outlined or filled) and a colour picker; 16 colours and three line widths. Shift draws straight lines (horizontal, vertical or 45°), squares and circles. One step of Undo (Undo again to redo). Keys: `p b e f l s r o` and Shift-R, Shift-O for the filled shapes, `i` for the picker, `1`–`3` for the width. | 24-bit BMP files, opened and saved with the standard dialogs. Paint's own pictures open in Paint from the Finder; any 24- or 32-bit BMP opens with File ▸ Open. |
| **Note Pad** | Eight pages of quick notes. Turn pages with the arrows or Command-[ and Command-]; Note ▸ Clear Page. The window can be resized. | Saves itself, two seconds after typing stops and when a page is turned or Note Pad quits, to `Note Pad File` in the `ninefold` folder (pages separated by form feeds). |
| **Console** | What Ninefold prints (the serial console's text), live, following new lines while the view is at the bottom; lines about errors are amber. Scroll with the scroll bar, the arrow keys, Page Up/Down, Home and End. Console ▸ Clear and Follow New Lines; File ▸ Save Log… writes it as a text file; Edit ▸ Copy copies it. | — |
| **Notes** | (the sample from [NATIVE.md](NATIVE.md), now with Find) Edit ▸ Find… looks for text in the front note, upper and lower case alike, from the selection on and round to the start; Find Again (Command-G) finds the next one. | Text files, with the standard dialogs. |
| **Mouse** control panel | Apple menu ▸ Mouse…: pointer tracking speed and double-click speed (slow, normal or fast), with a box to try double-clicking. | `mouse.tracking` and `mouse.doubleclick` in `ninefold/settings.txt`. |

The Keyboard and Date & Time control panels are Ninefold's own (Apple
menu); the Clock and the menu bar show the time they set.

![Console and Notes, with a word found](media/ninefold-apps-console.png)

Saving needs a writable card: the FAT volume must contain
`ninefold/allow-writes` (see [FILESYSTEM.md](FILESYSTEM.md)). The Clock and
Note Pad look for the `ninefold` folder beside `Applications`; if it isn't
there they keep their file next to the application instead.

## How they are built

Each application is one C file and a `resources.py`, built by one line in
the top `Makefile` with `nf_app` (see [NATIVE.md](NATIVE.md)):

```make
$(eval $(call nf_app,Calculator,apps/calculator/calculator.c,apps/calculator/resources.py))
```

| Application | Source | Notes |
|---|---|---|
| Calculator | `apps/calculator/` | `decimal.c` is the arithmetic, included by `calculator.c` and tested on the host (`tests/host/test_calculator.c`). |
| Clock | `apps/clock/` | `GetDateTime` and `SecondsToDate`; the face is a 32-bit `NewGWorld` copied with `CopyBits`. |
| Paint | `apps/paint/` | Two 576 × 432 GWorlds (the picture and its Undo copy), so its `'SIZE'` resource asks for a 4 MB heap. |
| Note Pad | `apps/notepad/` | Built as `NotePad` (make and spaces don't mix) and copied to the card as `Note Pad`. |
| Console | `apps/console/` | `klog_pos` and `klog_copy` read the kernel's log, the last 32 KB printed. |

They use only the Toolbox calls in the SDK. This round added a few to the
native call table (`src/toolbox/nfapi.h`, appended, so older applications
keep working): `NewGWorld` and `DisposeGWorld`; the Scrap Manager
(`ZeroScrap`, `PutScrap`, `GetScrap` and friends); the Toolbox Utilities
(`Munger`, the fixed-point maths, `GetDateTime`, `SecondsToDate`,
`DateToSeconds` and others in `toolbox/utils.h`); and `klog_pos` and
`klog_copy` for the Console. Each application's icon is drawn in
`tools/icons.py`.

## Trying them in QEMU

The serial console drives the pointer (`?` lists the keys). Two more help
scripted tests: `@x,y;` moves the pointer straight to a point, and while
typing (after `` ` ``), Control-Q holds the Command key for the next
character, so `` `^Qs` `` is Command-S.
