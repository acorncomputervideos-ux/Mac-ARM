# The Toolbox (milestone 6)

The Toolbox is Ninefold's clean-room reimplementation of the classic Mac OS
application programming interfaces, written in C from the published
*Inside Macintosh* documentation. It contains no Apple code. Function and
structure names follow the published API, so that the later 68k and
PowerPC layers (milestones 8 and 9) can map application calls to it 1:1.

Milestone 6 is built in four steps:

| Step | Contents | Status |
|---|---|---|
| **6a** | Guest memory, Memory Manager, Resource Manager, Font Manager, fonts loaded from the SD card | **done** |
| **6b** | QuickDraw: GrafPorts, regions, clipping, patterns, pen, lines, text through ports, CopyBits | **done** |
| **6c** | Event Manager, Window Manager, Menu Manager (from 'MENU' resources); the desktop shell rebuilt on them | **done** |
| **6d** | Control Manager, TextEdit, Dialog Manager ('DLOG'/'DITL'), Alerts; the shell uses scroll bars, radio buttons, a dialog and alerts | **done** |
| **6e** | Window contents drawn with QuickDraw through each window's port; the system and mono fonts in the built-in resources | **done** |

## Guest memory

Classic applications all share one **32-bit, big-endian** address space
and read and write Toolbox data structures directly. Ninefold therefore
keeps every structure that applications can see in *guest memory*, in the
exact Mac layout:

- `toolbox_init()` reserves 208 MB of RAM at boot: a 192 MB system zone
  from `0x10000` (32 MB before 0.79, 96 MB before 0.82), then the screen's pixels at `0xc000000`. Guest address 0 is its
  first byte; native code reaches guest address `a` as `G(a)`.
- Guest addresses below `0x10000` are kept free for the low-memory globals
  that classic code expects.
- `Ptr` and `Handle` are 32-bit guest addresses. Native code reads and
  writes guest memory with `rd16`/`rd32`/`wr16`/`wr32` (big-endian), never
  by casting to C structs, because of byte order and alignment.

## Memory Manager (`src/toolbox/memory.c`)

Heap zones with relocatable blocks (handles) and nonrelocatable blocks
(pointers), using the documented 32-bit zone header and 12-byte block
header layouts:

- **Handles:** `NewHandle`, `NewHandleClear`, `DisposeHandle`,
  `SetHandleSize`, `GetHandleSize`, `EmptyHandle`, `ReallocateHandle`,
  `RecoverHandle`, `HLock`/`HUnlock`, `HPurge`/`HNoPurge`,
  `HGetState`/`HSetState`, `HSetRBit`/`HClrRBit`, `MoveHHi`, `HLockHi`.
- **Pointers:** `NewPtr`, `NewPtrClear`, `DisposePtr`, `GetPtrSize`,
  `SetPtrSize`.
- **Zones:** `InitZone`, `GetZone`/`SetZone`, `SystemZone`, `HandleZone`,
  `PtrZone`, `FreeMem`, `MaxBlock`, `MaxMem`, `CompactMem`, `PurgeMem`,
  `MoreMasters`, `MemError`.
- **Copying:** `BlockMove`, `HandToHand`, `PtrToHand`, `PtrAndHand`,
  `HandAndHand`.

Zones can nest: an application heap is a zone inside a nonrelocatable
block of the system zone (R2), and `HandleZone`/`PtrZone` find the
innermost. `zone_forget` (Ninefold's own) stops a zone being one before
its block is freed. The Resource Manager loads a file's resources into
the zone that was current when the file was opened (the System and ROM
files': the system zone), and `rm_close_zone` closes an application's
files before its heap goes.

Every handle and pointer passed in is checked against its block before
anything changes (R3): a disposed handle, a pointer into a block, a
block of master pointers or the block a heap lives in is refused with
`memWZErr` and counted in `mm_bad_calls`. Every guest-memory accessor is
bounds-checked; an address outside guest memory goes to address 0 and
is counted in `guest_faults` (see [MAC68K.md](MAC68K.md#memory-r3)).

Allocation is first-fit. When a request does not fit, the zone is
compacted (unlocked relocatable blocks slide down and their master
pointers are updated). If that is not enough, purgeable blocks are
purged and the zone is compacted again. Locked and nonrelocatable blocks
never move. Not implemented yet: grow-zone and purge procedures, and
placing nonrelocatable blocks low by moving relocatable ones up.

## Resource Manager (`src/toolbox/resource.c`)

This reads resource forks in the documented format. Each open file's
resource map is kept in a handle in its on-disk layout, and every loaded
resource's handle is stored in the map's reference entry, as on Mac OS.

- **Files:** `OpenResFilePath` (native: a VFS path) or `OpenResFileWith`
  (any byte source), `CloseResFile`, `CurResFile`, `UseResFile`,
  `HomeResFile`.
- **Getting resources:** `GetResource`/`Get1Resource`,
  `GetNamedResource`/`Get1NamedResource`, `GetIndResource`,
  `CountResources`, `CountTypes`, `GetIndType` (and the `1` variants).
- **Handles:** `LoadResource`, `ReleaseResource`, `DetachResource`,
  `SetResLoad`.
- **Information:** `GetResInfo`, `GetResAttrs`, `GetResourceSizeOnDisk`,
  `ResError`.

The resource chain is searched from the current file down to the system
file, which is the first file opened. Purged resources are reloaded into
the same handle, and the `resLocked`, `resPurgeable` and `resSysHeap`
attributes are honoured.

Read-only for now: `AddResource`, `ChangedResource` and `WriteResource`
come with the Finder work. Until the File Manager (milestone 7), a
"resource file" is a plain file whose contents are a resource fork
(`*.rsrc`). Real resource forks will come from AppleDouble/MacBinary files
and HFS volumes.

`tools/rsrc.py` writes and dumps resource forks:

```sh
python3 tools/rsrc.py dump build/System.rsrc
```

## Font Manager (`src/toolbox/fonts.c`)

It reads font families (`'FOND'`) and bitmapped fonts (`'NFNT'`) from the
resource chain, in the formats documented in *Inside Macintosh: Text*.

- **API:** `GetFNum`, `GetFontName`, `RealFont`.
- **Native API:** `fm_get(family, size, style)` picks the best strike,
  with fallbacks to the nearest size, plain style, the application font,
  then the system font. `fm_draw` and `fm_text_width` handle drawing and
  measuring.
- **Synthetic styles:** bold and underline (QuickDraw-style
  emboldening adds 1 pixel per character). A bold-italic request gets the
  italic strike, emboldened.
- **Smooth text:** each strike can have an `'NGRY'` resource with the
  same ID as its NFNT: the glyphs as 4-bit coverage (anti-aliased),
  a Ninefold format described at the top of `fonts.c`. Its metrics and
  advances are the NFNT's, so smooth and 1-bit text take the same room.
  `fm_draw` has three modes: `FM_SET` draws the 1-bit glyphs, `FM_BLEND`
  blends the colour into the pixels by coverage (the desktop's own text),
  and `FM_COVER` returns the coverage. QuickDraw's `DrawText` blends
  `srcOr` and `srcCopy` text in the foreground colour into 32-bit ports,
  inside the port's clip; other transfer modes, 1-bit bitmaps and text
  recorded into regions use the 1-bit glyphs. Classic applications and
  native ones get smooth text without changes.

### Ninefold's fonts

`tools/mksystem.py` builds `System.rsrc` from the BDF fonts in
`third_party/fonts/`. The file goes on the SD card at
`ninefold/System.rsrc`; `make sdimage` and `make install` put it there.

| Family ID | Name | Sizes (plain, bold, italic) | Made from | Plays the role of |
|---|---|---|---|---|
| 0 | Ninefold System | 12 | Inter SemiBold | the system font (menus, titles) |
| 2 | Ninefold Book | 9, 10, 12, 14, 18, 24, 30, 36 | Caladea | a book serif (New York's number) |
| 3 | Ninefold Sans | 9, 10, 12, 14, 18, 24, 30, 36 | Inter | the application font (`applFont` = 1 maps here) |
| 4 | Ninefold Mono | 9, 10, 12, 14 | JetBrains Mono | the fixed-width font |
| 20 | Ninefold Serif | 9, 10, 12, 14, 18, 24, 30, 36 | Liberation Serif (Times metrics) | Times's number |
| 21 | Ninefold Grotesque | 9, 10, 12, 14, 18, 24, 30, 36 | Liberation Sans (Helvetica/Arial metrics) | Helvetica's number |
| 22 | Ninefold Typewriter | 9, 10, 12, 14 | Liberation Mono (Courier metrics) | Courier's number |
| 240 | Ninefold Rounded | 12 | Nunito ExtraBold | a system font choice |
| 241 | Ninefold Casual | 12 | Comic Neue Bold | a system font choice |
| 242 | Ninefold Future | 12 | Exo 2 Bold | a system font choice |
| 243 | Ninefold Pixel | 12 | Jersey 10 (crisp, no grey) | a system font choice |
| 244 | Ninefold Arcade | 12 | original, 8 by 8 dots (`apps/common/eightbit.py`) | a system font choice |

The family numbers are the classic ones that applications ask for by
number, so a program that asks for Times, Helvetica or Courier by number
gets a font with matching widths. Since 0.63 `GetFNum` also finds them
by the classic names, which is Ninefold's own choice: Chicago and
Charcoal give the system font, New York and Palatino Ninefold Book,
Geneva Ninefold Sans, Monaco Ninefold Mono, Times (and Times New Roman)
Ninefold Serif, Helvetica (and Arial) Ninefold Grotesque, Courier (and
Courier New) Ninefold Typewriter. A family installed under the name
itself comes first, and `GetFontName` still gives the Ninefold name. The Font
Manager doesn't scale strikes: a size between two strikes gets the
nearest one (the larger on a tie), so 30 and 36 point strikes were added
in 0.63 for headings. The names and the glyphs are our own
renderings: no Apple fonts are included or needed. The source fonts are
under the SIL Open Font License 1.1, and our versions keep their
licences and use Ninefold names (see `third_party/README.md`). The
greymaps were rendered once by `tools/makefonts.sh`, which needs Pillow
and the outline fonts; building Ninefold does not. `tools/mksystem.py`
turns each into an NFNT (the greymap thresholded) plus an NGRY.

### The system font choice (0.74)

The Appearance control panel has a **System font** list under the themes:
Ninefold System (the default), Grotesque (Ninefold Grotesque Bold), Book
(Ninefold Book Bold), Rounded, Casual, Future, Pixel and Arcade, each shown in
its own letters. The choice is saved as `appearance.font` in
`settings.txt`. `fm_sysfont_choose` makes `fm_get` answer requests for
family 0 (and so for Chicago and Charcoal, which name it) with the
chosen family and style, so the menus, window titles, dialogs and the
desktop's own text change at once, in applications too, as the
Appearance control panel's system font did on Mac OS 8.5 and later.
Requests for any other family are unchanged, and `GetFontName(0)` still
gives Ninefold System. The four new families have one 12-point strike
each, rendered by `tools/makefonts.sh` with `makebdf.py`'s `px=`,
`fit`, `crisp` and `fill=` options; they are sized so their letters
match Ninefold System's (capitals 9 or 10 pixels) and fit the 20-pixel
menu bar, which `tests/host/test_fonts.c` checks. Fonts are not taken
from Apple: no Chicago, Charcoal or other Apple font is included, and
the names are our own.

Notes has Font and Size menus (`AppendResMenu` with `'FOND'`; it lists a
family once, even when the ROM has it too).

The desktop draws with these fonts as soon as the SD card is mounted. The
built-in 7×13 font is the fallback until then, or if `System.rsrc` is
missing.

## QuickDraw (`src/toolbox/quickdraw.c`, `region.c`, `qdshapes.c`)

QuickDraw draws into the screen's back buffer, which lives in guest
memory at `0x2000000` as a 32-bit PixMap in Mac byte order (big-endian
`xRRGGBB`). `gfx_present` converts it to the display's format, so classic
code can write the screen directly, as it expects to.

- **Ports:** `InitGraf` (QDGlobals at the documented negative offsets from
  `qd.thePort`: `randSeed`, `screenBits`, `arrow`, the five patterns),
  `OpenPort`/`InitPort`/`ClosePort`, `OpenCPort`/`InitCPort`/`CloseCPort`,
  `SetPort`/`GetPort`, `SetPortBits`, `PortSize`, `MovePortTo`,
  `SetOrigin`, `SetClip`/`GetClip`/`ClipRect`, `GlobalToLocal`/`LocalToGlobal`.
  `GrafPort` and `CGrafPort` use the documented 108-byte layouts.
- **Colour and patterns:** `ForeColor`/`BackColor` (the eight old
  colours), `RGBForeColor`/`RGBBackColor`, `GetForeColor`/`GetBackColor`,
  `BackPat`, `PenPat`. Colour ports keep their patterns in `PixPat`
  handles.
- **Pen and lines:** `PenSize`, `PenMode`, `PenNormal`, `HidePen`/`ShowPen`,
  `GetPen`, `MoveTo`/`Move`, `LineTo`/`Line`.
- **Shapes:** Frame/Paint/Erase/Invert/Fill for `Rect`, `Oval`,
  `RoundRect`, `Arc`, `Rgn` and `Poly`; `OpenPoly`/`ClosePoly`/`KillPoly`/
  `OffsetPoly`.
- **Regions:** `NewRgn`, `DisposeRgn`, `CopyRgn`, `SetEmptyRgn`,
  `SetRectRgn`, `RectRgn`, `OpenRgn`/`CloseRgn`, `OffsetRgn`, `InsetRgn`,
  `SectRgn`, `UnionRgn`, `DiffRgn`, `XorRgn`, `PtInRgn`, `RectInRgn`,
  `EqualRgn`, `EmptyRgn`.
- **Text:** `TextFont`, `TextFace`, `TextMode`, `TextSize`, `DrawChar`,
  `DrawString`, `DrawText`, `CharWidth`, `StringWidth`, `TextWidth`,
  `GetFontInfo`, all through the Font Manager.
- **Bits:** `CopyBits` (any scaling, nearest neighbour, with a mask region,
  and between 1-bit and 32-bit bitmaps), `ScrollRect`. Offscreen drawing
  uses 32-bit GWorlds (`qd_new_gworld`, `GetGWorldPixMap`).
- **Transfer modes:** the 16 boolean modes (`srcCopy` … `notPatBic`),
  `transparent`; `hilite` currently inverts.
- **Utilities:** `SetRect`, `OffsetRect`, `InsetRect`, `SectRect`,
  `UnionRect`, `PtInRect`, `EqualRect`, `EmptyRect`, `Pt2Rect`, `SetPt`,
  `AddPt`, `SubPt`, `Random` (the Park–Miller generator kept in
  `qd.randSeed`).

**How it works.** Every drawing call turns its shape into a region and
intersects it with the port's `visRgn`, `clipRgn`, `portRect` and the
bounds of its bits. The result is painted with the pattern and mode. A pixel
belongs to a shape when its centre does. This one rule (in integer
arithmetic: the kernel has no floating point) defines ovals, arcs, round
rectangles and polygons, so adjacent shapes and arcs that share an edge never
overlap or leave gaps. `OpenRgn` combines framed shapes by exclusive-or and
closed line paths by the even-odd rule.

**Region format.** Regions keep the documented 10-byte header (`rgnSize`,
`rgnBBox`), and rectangular regions are exactly those 10 bytes, as
applications assume. Apple never documented the data that follows for
other shapes, and applications are not supposed to read it. Ninefold
uses its own format: bands `{top, bottom, n, n × (left, right)}`, ending
with `0x7FFF`.

**Pictures** (8d, `src/toolbox/picture.c`): `OpenPicture`,
`ClosePicture`, `DrawPicture`, `KillPicture`, `GetPicture` and
`PicComment`, from the PICT format in *Imaging With QuickDraw* (chapter 7
and appendix A); no Apple code. `DrawPicture` plays version 1 and
version 2 pictures, scaled to the destination rectangle: rectangles,
rounded rectangles, ovals, arcs, polygons, lines, text with its font,
size and style, pen and fill patterns, RGB colours, the clip, and
`BitsRect`/`PackBitsRect`/`DirectBitsRect` pixels at 1, 2, 4, 8, 16 and 32
bits (all four pack types). While a picture is open, what the port draws
is recorded as an extended version 2 picture instead (pixels as
`DirectBitsRect` with PackBits planes, as QuickDraw writes them), with
the clip kept to the picture's frame. Regions in pictures are read as
their bounding box, because Apple never documented the data inside a
region; recording writes a region that isn't a rectangle as the
rectangles it is made of. Full-colour pixel patterns in a picture are
drawn with their black-and-white pattern, and QuickTime-compressed
pictures (opcode `$8200`) are skipped. `tests/host/test_picture.c`
checks that pictures written by Netpbm's `ppmtopict` and by ImageMagick
draw pixel for pixel as their source images, that recorded pictures play
back as the drawing they recorded (also scaled, and nested), and that
3000 damaged pictures neither crash nor corrupt the heap;
`check_pict_ours.py` has ImageMagick read a picture Ninefold recorded.

**Not done yet:** indexed
colour (2/4/8-bit pixels, colour tables, the Palette Manager), colour
patterns (`PixPat` type 1), the arithmetic modes (`blend`, `addOver`, …),
italic/outline/shadow text styles, `spExtra` (`SpaceExtra` keeps it in
the port but text doesn't use it yet), and `grafProcs` bottlenecks.

**Since 8e:** `GetPixel`, `GetPenState`/`SetPenState`, `CopyMask` (the
source where the mask is black, mapped onto the destination like the
source), `ScalePt`, `MapPt`, `MapRect`, `MapRgn` (every band and span
edge mapped, so the region scales exactly) and `MapPoly`; `SpaceExtra`
and `ColorBit` are kept in the port. Checked by `tests/host/test_utils.c`.

**Demo.** *Special > QuickDraw Demo* (with Option held) opens a window whose content is
drawn entirely through QuickDraw calls in a colour port
(`src/ui/qddemo.c`):

![QuickDraw Demo in QEMU](media/ninefold-m6b-quickdraw.png)

## Printing to PDF

`src/toolbox/print.c` turns QuickDraw pictures into PDF pages; the Print
Manager (`src/mac68k/printing.inc`, see
[MAC68K.md](MAC68K.md#printing)) records each printed page as a picture
with `OpenPicture` and hands it over with `pic_take`, which ends the
recording and returns the picture's bytes without making a `PicHandle`.
It is Ninefold's own code, written from the PICT format in *Inside
Macintosh: Imaging With QuickDraw* (appendix A) and the PDF 1.4
reference; it uses no PDF library.

* `pdf_new`, `pdf_page` (a picture, the paper's size and where the page
  sits on it), `pdf_pages`, `pdf_finish` (the document, with its title)
  and `pdf_free`.
* Each page is a content stream in QuickDraw's coordinates: one matrix
  turns the page over (PDF counts up from the bottom) and moves it by the
  margins. The picture's clip region and frame clip it.
* Rectangles, ovals, rounded rectangles, arcs, polygons and regions are
  PDF paths, filled or outlined. QuickDraw's pen hangs below and to the
  right of the line: a frame is filled as the shape less the shape inset
  by the pen (even-odd), and a line is the outline the pen rectangle
  sweeps from one end to the other, so thick pens print as they draw.
  Arcs use a table of sines every 3°; numbers are written in hundredths,
  with no floating point (the kernel has none).
* Colours are RGB. A pattern prints as the mix of its foreground and
  background colours in the proportion of its bits (a 50% gray is
  gray); `patXor` and the inverting modes use a Difference blend.
* Text is set in the 14 standard PDF fonts with the Mac Roman encoding:
  Times for serif families, Courier for monospaced ones, Symbol for
  Symbol and Helvetica otherwise; bold and italic choose the face. Text
  prints at the size asked for even when the screen only has a smaller
  bitmap strike, as a PostScript printer prints it, so lines can be a
  little longer on paper than on the screen.
* Pixel images (`CopyBits` while recording, which always records 32-bit
  pixels) become RGB image objects compressed with RunLength; with the
  `srcOr` or transparent modes, white pixels are left out with a mask.
* Pictures can be version 1 or 2; opcodes it doesn't draw (comments,
  PostScript, QuickTime) are skipped by their lengths.

`tests/host/test_print.c` draws two pages with QuickDraw into a picture,
converts them, and checks the PDF with `pdfinfo` (structure, page count,
title) and pixel by pixel after `pdftoppm` renders it.

## Event Manager (`src/toolbox/eventmgr.c`, `eventsrc.c`)

- **Calls:** `GetNextEvent`, `WaitNextEvent` (sleep in ticks, `mouseRgn`
  for mouse-moved `osEvt`s), `EventAvail`, `PostEvent`, `FlushEvents`,
  `GetMouse`, `Button`, `StillDown`, `WaitMouseUp`, `TickCount`,
  `GetDblTime`, `GetCaretTime`, `GetKeys`, and the cursor calls
  `InitCursor`, `SetCursor`, `HideCursor`, `ShowCursor`, `ObscureCursor`.
- `EventRecord` and the event codes, masks and modifier bits are the
  documented ones (`btnState` is set while the button is *up*).
- The queue holds 32 events; when full the oldest is dropped. Activate
  events come first, then queued events, then update events, then
  high-level events (Apple events, since 8k), then null events, as on
  Mac OS. Activate and update events are not queued: the Window Manager
  supplies them. The Process Manager supplies the high-level events, each
  to the process it is for.
- **Input** (`eventsrc.c`) turns the kernel event queue into events. USB
  keys carry their HID usage, translated to the Mac virtual key codes
  (`keyCodeMask`). Key-up, auto-key and modifier changes are reported. A
  right click is a control-click. The serial console is a "mouse keys"
  pointer device by default (keys in [HARDWARE-SETUP.md](HARDWARE-SETUP.md)).
- **Cursor:** the pointer is an overlay that `gfx_present` draws over the
  screen; it is never in the back buffer, so drawing never has to hide
  it. `SetCursor` takes a 16×16 `Cursor` with mask and hot spot.

## Keyboard layouts (`src/toolbox/kchr.c`)

- Layouts are `'KCHR'` resources in the ROM, made by `tools/kchr.py` from
  a table of each layout's keys (written for Ninefold from the printed
  keyboards; no Apple resource is used): U.S., British, German, French,
  Spanish, Italian, Swedish, Danish, Norwegian and Portuguese.
- The format is the documented one (*Inside Macintosh: Text*, "Keyboard
  Resources"): a modifier map choosing one of six tables (plain, Shift,
  Caps Lock, Option, Option-Shift, Control), then dead-key records each
  listing its completions and the accent to type when none matches.
  Either Alt key is Option, so Alt Gr types the symbols printed on the
  right of the keys.
- `KeyTranslate` works on any version-2 `'KCHR'` an application passes it
  (and keeps its dead-key state); `kbd_translate` is the same through the
  layout in use. A dead key types nothing; the next key gives the
  combined letter (`^` then `e` is `ê`), or the accent then the key.
- The **Keyboard** control panel (Indigo menu, Settings) lists the layouts, saves the
  choice as `keyboard.layout` in `settings.txt`, and has a line to try it.

## Date and time (`src/kernel/clock.c`)

- The Pi 400 has no battery-backed clock and Ninefold doesn't fetch network time, so
  the time is an offset from the ARM generic timer. It is saved as
  `clock.time` (Mac seconds) when set, every 15 minutes, and at Restart
  and Shut Down; at start the clock carries on from it. Time spent
  switched off is lost, so the clock is behind after a power-off until it
  is set again. With no saved time it counts from the time the kernel was
  built, and Date & Time says so in red.
- `GetDateTime`, `ReadDateTime`, `SetDateTime` and the low-memory `Time`
  use it, as do the dates of files written to FAT volumes.
- The **Date & Time** control panel (Indigo menu, Settings): click a field, then type
  digits or use the arrows (or Tab and the arrow keys), and click Set or
  press Return. Options: 24-hour clock (`clock.24h`) and the menu-bar
  clock (`clock.menubar`).

## Window Manager (`src/toolbox/windows.c`)

- A window is a `CWindowRecord` in guest memory, in the documented
  156-byte layout (colour port first, then `windowKind`, `visible`,
  `hilited`, `strucRgn`, `contRgn`, `updateRgn`, … `refCon`). Since 8f,
  `NewWindow` and `GetNewWindow` give a window a black-and-white
  `GrafPort` (108 bytes, `portBits` with its bounds) and `NewCWindow` and
  `GetNewCWindow` a `CGrafPort`, as on a Mac; `NewDialog` and
  `NewColorDialog` likewise, and `GetNewDialog` and alerts make a colour
  port when there is a `'dctb'` or `'actb'`. Regions are in global
  coordinates.
- **Calls:** `InitWindows`, `NewWindow`, `NewCWindow`, `GetNewWindow`,
  `GetNewCWindow` (from 'WIND', with the centring position codes),
  `CloseWindow`, `DisposeWindow`, `ShowWindow`, `HideWindow`, `ShowHide`,
  `SelectWindow`, `HiliteWindow`, `BringToFront`, `SendBehind`,
  `FrontWindow`, `FindWindow`, `MoveWindow`, `SizeWindow`, `DragWindow`,
  `DragGrayRgn`, `GrowWindow`, `TrackGoAway`, `TrackBox`, `ZoomWindow`,
  `CollapseWindow`/`IsWindowCollapsed` (Mac OS 8), `DrawGrowIcon`,
  `SetWTitle`/`GetWTitle`, `SetWRefCon`/`GetWRefCon`, `GetWVariant`,
  `InvalRect`/`InvalRgn`/`ValidRect`/`ValidRgn`, `BeginUpdate`/`EndUpdate`,
  `CheckUpdate`, `PaintOne`, `PaintBehind`, `CalcVis`, `CalcVisBehind`,
  `GetGrayRgn`, `GetWMgrPort`.
- **Definitions:** document windows (with and without grow and zoom
  boxes), `dBoxProc`, `plainDBox`, `altDBoxProc`, `movableDBoxProc` and
  `rDocProc`, drawn by Ninefold's own Platinum-style definition in the
  Window Manager port. `windowDefProc` holds the procID. Any other
  definition ID uses a 68k 'WDEF' of that ID, through the 68k
  dispatcher (8f, [MAC68K.md](MAC68K.md#definition-procedures)).
- **The dragged outline** (`DragGrayRgn`, `GrowWindow`, the Drag Manager's)
  is shown above the picture as it goes to the display (1.3.1,
  `wm_hooks.outline`, `gfx_outline_set`). Before, it was XORed into the
  picture; programs that play sound go on running during a drag, and what
  they painted over it left dots behind. A 'WDEF' that draws its own
  (`wGrow`) still XORs, as does an outline of more than 512 boxes.
- **Repainting** works the classic way: a window's visible region is the
  desktop minus the windows in front of it. When the order or position
  changes, each window repaints only the area it newly gained: its frame
  is drawn at once, and its content is erased and added to its update
  region, which the application draws on the update event. `MoveWindow`
  copies the pixels that stay visible with `CopyBits`.

## Menu Manager (`src/toolbox/menus.c`)

- Menus are `MenuInfo` records in guest memory in the documented layout,
  so a 'MENU' resource is used as it is. The menu bar list is the
  documented one, and `GetNewMBar` reads 'MBAR'.
- **Open menus are a layer** (0.994): on the desktop a menu is drawn into a
  layer over the screen (`mm_hooks.layer`, `src/ui/menulayer.c`), so programs
  go on drawing beneath it, and nothing has to be put back when it closes. If
  another program comes to the front, `mm_cancel_select` closes the menu and
  `MenuSelect` returns 0.
- **Calls:** `InitMenus`, `NewMenu`, `GetMenu`, `DisposeMenu`,
  `AppendMenu` and `InsertMenuItem` (with the metacharacters
  `; ^ ! < / (` and Return), `DeleteMenuItem`, `AppendResMenu`,
  `InsertMenu`, `DeleteMenu`, `ClearMenuBar`, `DrawMenuBar`,
  `InvalMenuBar`, `GetMenuBar`, `SetMenuBar`, `GetMenuHandle`,
  `GetMBarHeight`, `MenuSelect`, `MenuKey`, `HiliteMenu`, `FlashMenuBar`,
  `CountMenuItems`, `Get`/`SetMenuItemText`, `EnableItem`, `DisableItem`,
  `CheckItem`, `Set`/`GetItemMark`, `Set`/`GetItemCmd`,
  `Set`/`GetItemStyle`, `CalcMenuSize`.
- Menus are **sticky** as in Mac OS 8: press-and-release on a title
  leaves the menu open, and the next click chooses. The arrow keys and
  Return work in an open menu; Escape or Command-period cancels. A chosen
  item blinks.
- Menus are drawn by Ninefold's own Platinum-style definition with
  QuickDraw; what is under a menu is saved in an offscreen GWorld and put
  back with `CopyBits`. A one-character title of `0x14` shows the system
  logo (the Apple-menu position). A menu whose `menuProc` is a handle to
  a 68k 'MDEF' (`GetMenu` loads the one its 'MENU' names) is sized, drawn
  and tracked by that code instead (8f).
- While `MenuSelect` runs, every click is the menu's: the Process Manager
  doesn't give a click over the desktop or another application's window
  to the Finder or that application (`mm_selecting`).
- **The Application menu** (R1a) is the system's, at the right end of
  every menu bar (left of the CPU meter and the clock), as on Mac OS 8
  and 9. Its title is the front application's icon (from its bundle, or
  the generic application icon; the system logo for the Finder) and name.
  It lists Hide *front*, Hide Others, Show All, then the Finder and every
  running application, native or 68k, with a check by the front one.
  Choosing one brings it forward; Hide takes away a process's windows
  until it comes forward again or Show All. The Process Manager fills it
  each time it opens (`mm_hooks.app_build`) and gets the choice
  (`app_choose`); `MenuSelect` returns 0, so applications never see it.
  It is not in the application's menu list (`GetMenuBar`), `DeleteMenu`
  and `ClearMenuBar` leave it, and the arrow keys reach it. Its ID is
  `kApplicationMenuID` (−16489).

**Not yet:** hierarchical and pop-up menus, colour tables ('mctb', 'wctb'), the Help menu's balloon items,
`MenuChoice`, and the Window Manager's `GetAuxWin` family.

## Control Manager (`src/toolbox/controls.c`)

Controls are `ControlRecord`s in guest memory in the documented 296-byte
layout, chained from the window's `controlList`, so that 68k and PowerPC
code will later see the fields they expect. `contrlDefProc` holds the
definition ID rather than a 'CDEF' handle: the standard controls are
built in, in a Platinum look drawn with QuickDraw. Any other definition
ID uses a 68k 'CDEF' of that ID (8f), which draws and hit-tests the
control; its indicator is dragged as a gray outline from `thumbCntl` and
`calcCRgns` and placed with `posCntl`, unless `dragCntl` drags it itself.

- Kinds: push buttons (0 / 368), check boxes (1 / 369), radio buttons
  (2 / 370), scroll bars (16, 384, 386 live), progress bars (80),
  separators (144) and group boxes (160). `useWFont` (+8) draws the title
  in the window's font instead of the system font.
- `NewControl`, `GetNewControl` ('CNTL'), `DisposeControl`,
  `KillControls`, `ShowControl`/`HideControl`, `DrawControls`,
  `Draw1Control`, `UpdateControls`, `HiliteControl` (255 dims a control).
- `FindControl`, `TestControl`, `TrackControl`. Arrows and page areas
  repeat after 18 ticks, then every 3, calling the action procedure; the
  thumb follows the mouse live and calls the action with `inThumb`.
  `kUseStoredAction` uses the procedure set with `SetControlAction`.
- `MoveControl`, `SizeControl`, `Set`/`GetControlValue`, `Minimum`,
  `Maximum` (values are clamped), `Title`, `Reference`, `Variant`,
  `GetControlBounds`, `IsControlVisible`/`Active`.
- `SetControlData` supports the default-button tag (`'dflt'`): the button
  gets the thick ring of a default button.

Not yet: pop-up menus, sliders, little arrows, tabs, and
the rest of the Appearance Manager's control tags. A native C action
procedure is a host function pointer kept outside guest memory; 68k
action procedures come with milestone 8.

## TextEdit (`src/toolbox/textedit.c`)

TextEdit with the documented `TERec` layout (line starts at
offset 96): `TENew`, `TEDispose`, `TESetText`, `TEGetText`, `TECalText`,
`TESetSelect`, `TEActivate`/`TEDeactivate`, `TEIdle` (blinking caret),
`TEKey` (typing, backspace, forward delete, the four arrows), `TEClick`
(drag selection, shift-extend, double-click selects a word), `TEUpdate`,
`TETextBox`, `TEScroll`, `TESetAlignment`, `TEInsert`, `TEDelete`,
`TECut`/`TECopy`/`TEPaste`, `TEGetOffset`,
`TEGetPoint`. Lines wrap at word boundaries inside the destination
rectangle; drawing is clipped to the view rectangle. Since 8i the TextEdit
scrap is the low-memory `TEScrpHandle`/`TEScrpLength`, copying also puts
the text on the desk scrap, and `TEFromScrap`/`TEToScrap` move it between
them. Since 0.61 `TEStyleNew` makes styled records (style runs, a style
table, per-line heights, the `'styl'` scrap), as described in
[MAC68K.md](MAC68K.md#styled-textedit-pixel-patterns-and-the-drag-manager-061).
Not yet: auto scrolling and the click loop hook.

## Dialog Manager and alerts (`src/toolbox/dialogs.c`)

A dialog is a `DialogRecord` (170 bytes): a window with `windowKind =
dialogKind`, then the item list, the TextEdit record its edit fields
share, the current edit field and the default item. Item lists are
'DITL's; each item's placeholder holds its control handle or its text
handle as on the Mac, and the current edit field's text handle *is*
TextEdit's text, so `GetDialogItemText` reads what was typed.

- `NewDialog`, `NewColorDialog`, `GetNewDialog` ('DLOG'), `CloseDialog`,
  `DisposeDialog`, `DrawDialog`, `UpdateDialog`.
- `ModalDialog`, `IsDialogEvent`, `DialogSelect`. The standard filter is
  always applied: Return and Enter choose the default item, Escape and
  Command-period the cancel item, with the button flashing. Clicks
  outside a modal dialog beep (`SysBeep` flashes the menu bar). Tab
  moves to the next edit field; Command-X/C/V/A work in edit fields.
  As on the Mac, `ModalDialog` returns each keystroke in an edit field
  as a hit on that item, so an application loops until a button is hit.
- `CountDITL`, `Get`/`SetDialogItem`, `Get`/`SetDialogItemText`,
  `SelectDialogItemText`, `Hide`/`ShowDialogItem` (the documented 16384
  offset), `FindDialogItem`, `SetDialogDefaultItem`,
  `SetDialogCancelItem`, `DialogCut`/`Copy`/`Paste`/`Delete`, `ParamText`
  (^0–^3 in static text).
- `Alert`, `StopAlert`, `NoteAlert`, `CautionAlert` from 'ALRT'
  resources: the stage word decides the default button (bit 3: item 2),
  the cancel item is the button titled "Cancel" (or the only button), and
  the alert is placed by its positioning word. The stop, note and caution
  icons are Ninefold's own drawings, made with QuickDraw polygons and
  ovals; they are not Apple's icons. `PlotIcon` draws 32×32 'ICON's.

Native extensions, until applications can supply 68k code: user items
are drawn by C functions registered with `dm_set_user_item`, and
`dm_hooks.other_event` receives what `ModalDialog` would otherwise have
to drop while a modal dialog is up: other windows' update and activate
events, null events (the shell keeps its clock and demo running),
disk events and application events.

Picture items draw their `'PICT'` (8d); a missing one is drawn as a
frame. Not yet: 'ictb'/'dctb' colour item
lists, alert sounds, the alert stages' beeps and "show the alert only the
nth time", and `DLGX`/`dftb` Appearance dialog features beyond default and
cancel items. Movable modal dialogs can be dragged by their title bar.

## List Manager (`src/toolbox/lists.c`)

An original implementation (8e) of the List Manager in *Inside
Macintosh: More Macintosh Toolbox*, chapter 4, reached by 68k
applications through `Pack0`. A list is a handle to a `ListRec` in the
documented layout, because applications read its fields (`rView`,
`visible`, `cellSize`, `dataBounds`, `vScroll`...). Cells are kept as
documented: all their data in the `cells` handle, in row order, with
`cellArray` holding each cell's offset (bit 15: selected), so a list
holds at most 32,767 bytes of data.

All the calls are there: `LNew`, `LDispose`, `LAddRow`, `LAddColumn`,
`LDelRow`, `LDelColumn`, `LSetCell`, `LAddToCell`, `LClrCell`,
`LGetCell`, `LFind`, `LGetSelect`, `LSetSelect`, `LNextCell`, `LRect`,
`LSearch`, `LSize`, `LCellSize`, `LDoDraw`, `LDraw`, `LScroll`,
`LAutoScroll`, `LUpdate`, `LActivate`, `LClick` and `LLastClick`.
`LClick` follows the documented selection rules (plain click and drag
selects a range, Shift extends it, Command toggles cells, the `selFlags`
bits such as `lOnlyOne` and `lNoExtend`), scrolls while the pointer is
outside the list, tracks the scroll bars, and reports double-clicks
(a second click on the same cell within the double-click time). The
click ends on the cell where the button came up, which may not be where
the pointer is by the time `LClick` sees the mouse-up event.

The standard list definition draws each cell's data as text in the
port's font and inverts selected cells (only while the list is active).
A list made with another `procID` uses the application's `'LDEF'`
resource of that ID; its code, like click-loop and search procedures, is
68k code that the dispatcher runs. A change of selection redraws the
cell (`lDrawMsg` with `lSelect`) rather than sending `lHiliteMsg`, which
custom definitions draw correctly either way; custom `'LDEF'`s run only
for 68k applications.

`tests/host/test_lists.c` checks the record, cell data through inserting
and deleting rows and columns, selection, searching, drawing, scrolling
and the scroll bar, and clicks driven by scripted mouse input.

## Toolbox utilities (`src/toolbox/utils.c`)

Since 8e: `Munger` (search, replace, insert and delete in a handle, with
the documented nil-pointer and negative-length cases), `NewString` and
`SetString`, and the calendar: `SecondsToDate` and `DateToSeconds`
(fields out of range carry over, as on the Mac). `test_utils` checks the
dates against Python's `datetime` and with 100,000 round trips.

Since 8f: the mathematical utilities `HiWord`, `LoWord`, `FixRatio`,
`FixMul` and `FixRound` (Fixed is 16.16; results that don't fit are the
largest Fixed of their sign, and a ratio over 0 is too), checked by
`test_utils`.

Since 8g: SANE, the floating-point packages (`Pack4` and `Pack5`) and
`Pack7`'s decimal conversions, in `src/sane/`: see [SANE.md](SANE.md).

## Scrap Manager (`src/toolbox/scrap.c`)

Since 8i: the desk scrap, one handle in the system zone for every
application, in the documented format (a type, a length and the data,
padded to an even length, for each item), described by `ScrapStuff` at
$960: `ZeroScrap` (its count goes up), `PutScrap`, `GetScrap` (the
length, and the item's offset; `noTypeErr` if there is none), `InfoScrap`,
and `LoadScrap`/`UnloadScrap`, which have nothing to do because the scrap
is never on disk.

## International Utilities and Script Manager (`src/toolbox/intl.c`)

Since 8i: Ninefold's own United States `'itl0'` and `'itl1'` tables
(unless a resource file has them), dates and times as text, sorting and
equality of Roman text, and the Script Manager's character, width and
truncation calls for one script. [MAC68K.md](MAC68K.md#more-of-the-toolbox-milestone-8i)
lists them and what they don't do.

## Apple Event Manager (`src/toolbox/aem.c`)

Since 8j: descriptors, lists, records and Apple events as handles in the
guest's memory, in Ninefold's own private format: create, duplicate,
dispose, count, put, get by keyword or index, size, delete, and coerce
(integers and booleans, four-character types, a single descriptor to a
list). It keeps track of the parameters a handler has read, for
`keyMissedKeywordAttr`. The `_Pack8` dispatcher, handler tables, sending
and the delivery of the required events to 68k applications are in
`src/mac68k/aevents.inc`; [MAC68K.md](MAC68K.md#apple-events-milestones-8j-and-8k)
says what is there and what isn't. `tests/host/test_aem.c` tests the
data model by itself. Since 8k Apple events also go between
applications and to the Finder, through the Process Manager
(`src/toolbox/process.c`), which keeps the Finder's queue and sends Quit
Application at Restart and Shut Down.

## Icons and bundles (`src/toolbox/icons.c`)
- **Calls:** `icon_get_family` (an `'ICN#'`/`'icl4'`/`'icl8'` family from
  the current file or along the resource chain), `icon_decode`,
  `icon_bundle_id` (a file type's icon family from the current file's
  `'BNDL'` and `'FREF'` resources, and the bundle's owner signature),
  `icon_darken`, and the standard 4-bit and 8-bit colour tables.
- **Sources:** *Inside Macintosh: More Macintosh Toolbox* ch. 5,
  *Macintosh Toolbox Essentials* ch. 7, *Imaging With QuickDraw* (colour
  tables). These are Ninefold's own calls, not the Icon Utilities API
  (`PlotIconID` and icon suites come later).
- How the Finder window uses them: [FILESYSTEM.md](FILESYSTEM.md#finder-windows-with-icons-milestone-7c).
- `icon_bundle_map` lists every file type a bundle gives an icon.
- **32-bit icons with soft edges** (R2i): `icon_get_family` uses an
  `'il32'` (32×32 colour) and `'l8mk'` (8-bit alpha) pair first, the
  format of Mac OS 8.5's icon suites, as published in the Icon Services
  documentation: each of the red, green and blue planes is run-length
  packed (a byte n < 0x80 is followed by n+1 literal bytes; n ≥ 0x80 by
  one byte repeated n−125 times). `icon_decode32` unpacks them. Older
  files keep working through `'icl8'`, `'icl4'` and `'ICN#'`.
  Decoded pixels are `0xTTRRGGBB`, where TT is transparency (0 opaque,
  255 clear). `icon_over` blends one pixel over another and `icon_half`
  makes the 16×16 small icon by averaging. QuickDraw's native blit
  blends by TT.
- **The icons themselves** are Ninefold's own drawings, made by
  `tools/icons.py` (a small drawing kit with 4×4 supersampling,
  gradients and a soft shadow). They are not Apple's icons. Every family
  is written in all four forms, so 1-bit and 8-bit screens still get a
  hand-tuned picture. `tools/r68bundle.py` gives a Retro68 application a
  creator, `'BNDL'`, `'FREF'` and an icon family after it is linked.
- **Disks and the Bin** (0.40): the hard disk is a metal drive with a
  front panel and a green light; the SD card is a dark card with gold
  contacts, a lock switch and a blue "SD" label; the Bin is a ribbed
  metal can with its lid on, or, when it holds something, with papers
  piled above the rim and the lid tipped open (families 9003, 9006 and
  9007). The desktop draws its card and Bin icons from these families
  and falls back to its older built-in pictures if the ROM lacks them
  ([picture](media/ninefold-disk-bin-icons.png)).

## The desktop database (`src/toolbox/desktopdb.c`)
- **Calls:** `dt_step` (scan a few folders), `dt_scanning`,
  `dt_add_appl`, `dt_get_appl` and `dt_get_icon` (what `PBDTGetAPPL` and
  `PBDTGetIcon` answer, *Inside Macintosh: Files* ch. 9), `dt_generation`,
  `dt_stats`, `dt_reset`. Ninefold's own calls and its own in-memory
  database; Apple's `Desktop DB` files are not read.
- Details: [FILESYSTEM.md](FILESYSTEM.md#the-desktop-database-milestone-7d).

## Icon positions (`src/ui/iconpos.c`)
- `iconpos_get`, `iconpos_set`, `iconpos_moved`, `iconpos_forget`,
  `iconpos_save`: where the user put icons, kept in Ninefold's own
  `ninefold/positions.txt`. Finder info locations are read through
  `vfs_dirent.loc_h` / `loc_v`. Dragging uses QuickDraw's `DragGrayRgn`.
- Details: [FILESYSTEM.md](FILESYSTEM.md#moving-files-and-placing-icons-milestone-7e).

## Resource formats

Resources follow the documented Mac formats byte for byte, so that real
application resources will load unchanged later:

| Type | Layout |
|---|---|
| 'WIND' | bounds (8), procID (2), visible (1 + fill), goAway (1 + fill), refCon (4) at 14, title at 18, then an optional positioning word at an even offset |
| 'DLOG' | bounds, procID, visible, goAway, refCon at 14, item list ID at 18, title at 20, optional positioning word |
| 'ALRT' | bounds, item list ID, stages (4 × 4 bits), optional positioning word |
| 'DITL' | count − 1, then per item: placeholder (4), bounds (8), type (1), data length (1), data padded to an even length |
| 'CNTL' | bounds, value, visible (1 + fill), max, min, procID, refCon at 18, title at 22 |

## Built-in resources (`tools/mkrom.py`)

The kernel carries a small resource file, `build/ROM.rsrc`, linked into
its image (`src/toolbox/romrsrc.S`). `toolbox_open_rom` opens it at the
bottom of the resource chain, as a Mac's ROM resources sit below the
System file. It is all original: the shell's menus ('MENU' 128–133,
'MBAR' 128), window templates ('WIND' 128 + kind), the scroll bar
('CNTL' 128), the New Folder dialog ('DLOG' 128, 'DITL' 131) and the
alerts: Restart and Shut Down confirmations and a general error
('ALRT'/'DITL' 128–130). The messages are Ninefold's own wording.

It also carries two fonts, made from the same BDF sources as the System
file: Ninefold System 12 (the system font, family 0) and Ninefold Mono 10
(family 4). Menus, window titles, dialogs and window contents therefore
have text before any SD card is read, as a Mac draws with the system
font from its ROM. The System file on the card, higher in the chain,
adds the other sizes and families.

![Booted without an SD card: the built-in fonts](media/ninefold-m6e-no-card.png)

## The desktop shell (`src/ui/desktop.c`)

The desktop is now written as a Toolbox application: `GetNewMBar`,
`GetNewCWindow` from the built-in resources, and a `WaitNextEvent` loop
that dispatches with `FindWindow`, `MenuSelect`/`MenuKey`, `DragWindow`,
`TrackGoAway`, `TrackBox`, and update events. Several windows can be
open at once. The desktop icons open with a double-click.

Every window's content is drawn with QuickDraw through the window's own
port, in local coordinates, as an application draws: on an update event
`BeginUpdate` restricts the visible region to the part that needs
redrawing and QuickDraw clips to it, so the content functions simply
draw everything. `src/ui/uidraw.c` is a thin kit over QuickDraw that kept
the old layouts: fills, frames, bevels, text placed by the top of its
line, and the shell's pictures and icons, which live in kernel memory
and are copied in with `qd_blit_native`. The Control Manager then draws
the window's controls. Only the desktop itself (pattern, picture,
icons) and the menu bar clock still go to the screen renderer directly.
The shell's windows and controls are:

- The Files and Text windows have vertical scroll bars ('CNTL' 128). The
  arrows scroll by a line, the page areas by a window less one line, and
  the thumb scrolls live. The arrow, Page Up/Down, Home and End keys and
  the space bar scroll the front window. A scroll bar is dimmed when
  there is nothing to scroll or its window is not in front.
- Desktop Settings chooses the picture mode with four radio buttons;
  the picture modes are dimmed while there is no picture.
- File > New Folder asks for the name in a movable modal dialog. A name
  that is empty, too long or contains `/`, `:` or `\` is refused with a
  stop alert, and so is a name the file system rejects; the dialog then
  stays open with the name selected.
- Special > Restart and Shut Down ask first with a caution alert;
  Return chooses the action, Escape cancels. Since 8k they then ask each
  running application to quit with a Quit Application Apple event, and
  are cancelled, with a stop alert that says why, if one can't be asked,
  refuses or hasn't quit after 20 seconds.
- **Desktop icons for every volume** (R1b): below the card, each other
  volume (an HFS partition or a mounted disk image) has its icon, and
  double-clicking it opens it in the Files window. The Bin sits at the
  bottom right.
- **Dragging** (R1b): an item dropped on a folder in the window, on
  "Enclosing Folder", or on a volume's desktop icon is moved there when
  it is on the same volume and copied there from another volume, as the
  Finder does (with the Replace alert when the name is taken, and the
  copy's progress in the strip under the window's title). Holding Option copies
  instead of moving; Option-dragging an item within its own window makes
  "*name* copy". A folder can't go inside itself, and a read-only volume
  says so.
- **Put Away** (File menu, Command-Y; R1b): an item in a Bin goes back
  to the folder it was in when it was moved to the Bin, or to its
  volume's top level if that folder has gone. Each Bin remembers where
  its items came from in a hidden `.origins` file (one line for each:
  its name in the Bin, a tab, its old path); Empty Bin removes it too.
- **The Copy window** (R1c): a copy (dragging, Duplicate) shows its
  progress in the strip under the window's title, and one that takes longer than
  half a second also gets a movable "Copy" window with the name, a bar,
  how much of how much, and a Stop button (Escape and Command-period
  stop too). `vfs_copy`'s progress callback returns whether to go on;
  a stopped copy ends with `E_CANCELED` and nothing of it left on the
  card. Other programs keep running while the Finder copies.
- **Selecting several items** (R1d): Shift-click (or Command-click) adds
  an item to the selection or takes it out; dragging from an empty place
  draws a dotted rectangle that selects what it touches (with Shift, it
  adds to the selection); Edit > Select All (Command-A) selects every
  item. Open, Move to Bin (also Command-Delete), Put Away, Duplicate and
  dragging (to a folder, a volume's icon, the Bin, or to new places in
  the window) work on the whole selection, and the strip sums it
  up ("Moved 3 items to the Bin."); the first error stops nothing but is
  the one shown. A plain click on an item of a selection keeps the
  selection, so that it can be dragged, and selects that item alone if
  the mouse comes up without a drag, as in the Finder.
- **Keys** (R1d): the arrow keys move the selection (in the icon view to
  the nearest icon that way); typing selects the first item whose name
  comes at or after what was typed (a pause of a second starts again);
  Command-Down opens the selection and Command-Up the enclosing folder,
  with the folder you came from selected. Return still renames.
- **Sorting** (R1d): View > by Name, by Date, by Size, by Kind, or a
  click on a column's title in the list view. Name puts folders first;
  Date is newest first; Size is biggest first, folders last; Kind sorts
  by kind, then name. The column it is sorted by is shaded, as in
  Mac OS 8 and 9. The choice is kept in `settings.txt` (`finder.sort`);
  in the icon view it orders the icons that have no place yet.

![The Restart confirmation alert](media/ninefold-m6d-alert.png)

![The Text window's scroll bar](media/ninefold-m6d-scroll.png)

![Desktop Settings radio buttons](media/ninefold-m6d-radios.png)

![Menus in milestone 6c](media/ninefold-m6c-menus.png)

## Threading

The Toolbox is single-threaded, like Mac OS: it is only called from the
desktop thread. The kernel's other threads (storage, USB) talk to it
through the event queue.

## Tests

`make test` runs these host test programs for the Toolbox (with
`test_picture`, `test_utils` and `test_lists`, described above, since 8d
and 8e):

- `test_memory`: directed checks, then 400,000 random operations against a
  shadow model in a roomy zone and a tight one, which exercises purging and
  out-of-memory. Zone consistency is checked after every step.
- `test_resource`: two resource files made with `tools/rsrc.py`, covering
  chain order, overrides, names, indexing, purging and reloading,
  attributes, `SetResLoad`, detach and close, and a corrupt file.
- `test_fonts`: family lookup and strike selection. It also draws every
  ASCII character of each font and compares the pixels with the BDF
  source.
- `test_region`: every region operation (sect, union, diff, xor, offset,
  inset, encode/decode) on random regions, checked pixel by pixel against
  a bitmap model.
- `test_quickdraw`: draws through ports into a 32-bit pixmap and checks
  the pixels: clipping, patterns, frames, lines and pen modes, colours,
  polygons, `OpenRgn`, arcs that tile an oval exactly, `CopyBits` scaling,
  masks and 1-bit sources, `ScrollRect`, `SetOrigin`, text against the
  Font Manager, drawing into a 1-bit `BitMap`, `CopyBits` into a port
  with nothing visible, and `qd_blit_native` (clipping and transparency).
- `test_events`: a fake clock and scripted input in place of the kernel:
  queue order and overflow, masks, `EventAvail`, `FlushEvents`, activate
  and update events relative to queued ones, `WaitNextEvent` sleeping and
  mouse-moved `osEvt`s, `Button`/`StillDown`, modifiers and key codes,
  `GetKeys`, and the cursor calls.
- `test_menus`: menus from the built-in 'MENU'/'MBAR' resources and from
  `AppendMenu`, item attributes, `MenuKey`, and `MenuSelect` driven by
  scripted mouse and keyboard input (press-drag-release, sticky clicks,
  keys, cancel). The screen must be exactly what it was after each menu
  closes.
- `test_windows`: directed checks (activation order, hiding, sending
  behind, moving, `GetNewCWindow`, `BeginUpdate`/`EndUpdate`), then 1,500
  random operations (select, move, hide, show, send behind, size,
  collapse, zoom, bring to front). Windows paint their content only on
  update events, as applications do. After every operation each screen
  pixel must show the front-most window covering it (content or frame)
  or the desktop, and exactly one window, the front one, must be
  highlighted.
- `test_controls`: control records and their fields, drawing checked at
  the pixel, values and clamping, hit testing, button tracking, the
  default ring, every scroll bar part, repeating arrow and page actions
  while the button is held, `kUseStoredAction`, live thumb dragging,
  horizontal bars, progress bars, clipping under a window in front,
  `MoveControl`/`SizeControl`/`DisposeControl`, `GetNewControl` and
  `KillControls`. `CONTROLS_PPM=file` saves a picture of the controls.
- `test_dialogs`: TextEdit (wrapping, typing and deleting, cut and paste,
  offset/point round trips, up and down arrows, clipping to the view,
  selection highlight, caret blinking, drag and double-click selection),
  then the New Folder dialog driven by scripted input (typing then
  Return, Escape, clicking Cancel, a click outside, an inactive default
  button), item text and selection, hiding and showing items, Tab
  between two fields, and stop, caution and note alerts with `ParamText`,
  checking the icons, the buttons and that the screen is restored
  afterwards. `ALERT_PPM=file` saves a picture of an alert.
