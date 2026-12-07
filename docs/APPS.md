# Built-in applications

Ninefold comes with a small suite of its own programs. They open from the
Apple menu, like desk accessories on a classic Mac.

![Paint, Note Pad, the Calculator and the Clock](media/ninefold-apps.png)

| App | What it does | Where it keeps things |
|---|---|---|
| **Text Editor** | Edits plain text (up to 32,000 characters) with TextEdit: Cut, Copy, Paste, Select All, scroll bar, resizable window, fixed-width or proportional font. Double-clicking a text file in the Finder opens it here. | Saves where the file came from; new documents go in `Documents` on the SD card. Line endings (LF, CRLF or CR) are kept. |
| **Calculator** | Four functions, percent, plus/minus. Type on the keyboard or click. Edit ▸ Copy copies the result. | Exact decimal arithmetic, so 0.1 + 0.2 = 0.3. |
| **Clock** | Analog face with a second hand, the time and date, and an alarm (Hour and Min buttons; Shift goes back). The alarm rings even with the window closed. | `clock.alarm` in `settings.txt`. |
| **Note Pad** | Eight pages of notes. Turn pages with the arrows or Command-[ and Command-]. | Saves itself to `ninefold/notepad.txt` (pages separated by form feeds). |
| **Paint** | Pencil, brush, eraser, fill, line, rectangle, oval (outlined or filled) and spray, 16 colours, three line widths, one step of Undo (Undo again to redo). Keys: P B E F L R O, Shift-R and Shift-O for filled shapes, S, and 1–3 for the width. While Paint is open, double-clicking a BMP in the Finder opens it here. | 24-bit BMP files in `Documents`. |
| **Date & Time** | Sets the clock and chooses a 12- or 24-hour clock. The menu bar shows the time of day once the clock is set. | `clock.time`, `clock.24h`. |
| **Mouse** | Tracking speed and double-click speed, with a box to try double-clicking. | `mouse.speed`, `mouse.doubleclick`. |
| **Keyboard** | Delay until repeat (or no repeat) and repeat rate for USB keyboards, with a line to try them. | `keyboard.delay`, `keyboard.rate`. |
| **Console** | The kernel log (what the serial console shows) live, with uptime, free memory and each core's load. Save Log writes `Documents/console.txt`. | — |

Saving needs a writable card: the FAT volume must contain
`ninefold/allow-writes` (see [FILESYSTEM.md](FILESYSTEM.md)). Settings are in
`ninefold/settings.txt`.

**The clock.** The Pi has no battery-backed clock. Ninefold keeps the time
set in Date & Time, saves it when it is set and before Restart or Shut Down,
and starts from there at the next boot (as Linux's `fake-hwclock` does).
Until it is set, the menu bar shows the time since boot. Network time comes
with networking (milestone 11).

## How an app is built

Until the Process Manager and the 68k/PowerPC engines exist (milestones 8
and 9), Ninefold's own programs are native C inside the desktop shell. Each
one is a `struct app` (`src/apps/app.h`): a name, a window size, an optional
menu, and hooks the shell calls from its `WaitNextEvent` loop:

```c
const struct app app_calculator = {
    .name = "Calculator", .width = 214, .height = 242,
    .draw = calc_draw, .click = calc_click, .key = calc_key,
    .edit = calc_edit, .can_edit = calc_can_edit,
};
```

| Hook | When |
|---|---|
| `open` | the window was just made (make controls, TextEdit records, offscreen worlds) |
| `draw` | an update event; the port is the window's and already clipped |
| `click`, `key` | a click in the content of the front window; a key without Command |
| `activate`, `idle`, `resized`, `close` | the window comes forward or goes behind; every pass of the loop; after zoom or grow; the close box (return false to cancel) |
| `command`, `adjust` | the app's own menu, shown while its window is in front |
| `edit`, `can_edit` | the Edit menu: Undo, Cut, Copy, Paste, Clear, Select All |

Apps draw only with the Toolbox (QuickDraw, TextEdit, the Control and Dialog
Managers), so turning them into separate applications later is mostly
packaging. `src/apps/apps.c` is the glue to the shell, and
`src/apps/apphelp.c` has the shared Save dialog and alerts (`'DLOG'` 129,
`'ALRT'` 140 and 141 in the built-in resources). To add an app, write
`src/apps/<name>.c` with a `struct app`, declare it in `app.h` and list it in
`apps[]` in `apps.c`.

New Toolbox pieces that came with the apps:

- Date and time utilities (`src/toolbox/datetime.c`): `GetDateTime`,
  `SetDateTime`, `SecondsToDate`, `DateToSeconds` (seconds since 1904).
- `GetDblTime` follows the Mouse panel; key repeat follows the Keyboard panel.
- `te_set_scrap` puts text on TextEdit's scrap (Copy from the Calculator and
  the Console).
- `wm_draw_grow_box`: a size box without scroll bar edges.
- The kernel keeps its last 32 KB of output (`klog_copy`) for the Console.

## Testing

`make test` runs `test_apps`: the Calculator's arithmetic (including
rounding to 12 digits, scientific notation and exact decimal sums), and the
date conversions against the C library for every few days from 1904 to 2040.

For scripted runs in QEMU the serial console accepts `@x,y;` to move the
pointer, and Ctrl-Q before a character (while typing) to send it with the
Command key.

![The Text Editor with a file opened from the Finder](media/ninefold-apps-editor.png)

![The Console](media/ninefold-apps-console.png)
