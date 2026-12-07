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
| 6c | Event Manager, Window Manager, Menu Manager (from 'MENU' resources) | next |
| 6d | Control Manager, Dialog Manager ('DLOG'/'DITL'), Alerts; the desktop shell rebuilt on top | |

## Guest memory

Classic applications all share one **32-bit, big-endian** address space
and read and write Toolbox data structures directly. Ninefold therefore
keeps every structure that applications can see in *guest memory*, in the
exact Mac layout:

- `toolbox_init()` reserves 48 MB of RAM at boot: a 32 MB system zone
  from `0x10000`, then the screen's pixels at `0x2000000`. Guest address 0 is its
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
  emboldening adds 1 pixel per character).

### Ninefold's fonts

`tools/mksystem.py` builds `System.rsrc` from the BDF fonts in
`third_party/fonts/`. The file goes on the SD card at
`ninefold/System.rsrc`; `make sdimage` and `make install` put it there.

| Family ID | Name | Sizes | Made from | Plays the role of |
|---|---|---|---|---|
| 0 | Ninefold System | 12 | Inter Bold, rendered to bitmaps | the system font (menus, titles) |
| 3 | Ninefold Sans | 9, 10, 12, 12 bold | Inter Medium / Regular / Bold | the application font (`applFont` = 1 maps here) |
| 4 | Ninefold Mono | 10, 10 bold | X.Org misc-fixed 7×13 (public domain) | the fixed-width font |

The family numbers are the classic ones that applications ask for by
number. The names and the glyphs are our own. No Apple fonts are included
or needed. Inter is under the SIL Open Font License 1.1 (see
`third_party/fonts/OFL.txt`). The bitmaps were made once with
`tools/makebdf.py`, which needs Pillow; building Ninefold does not.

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

**Not done yet:** pictures (`OpenPicture`/`DrawPicture`), indexed
colour (2/4/8-bit pixels, colour tables, the Palette Manager), colour
patterns (`PixPat` type 1), the arithmetic modes (`blend`, `addOver`, …),
italic/outline/shadow text styles, `spExtra`, and `grafProcs`
bottlenecks.

**Demo.** *Special > QuickDraw Demo* opens a window whose content is
drawn entirely through QuickDraw calls in a colour port
(`src/ui/qddemo.c`):

![QuickDraw Demo in QEMU](media/ninefold-m6b-quickdraw.png)

## Threading

The Toolbox is single-threaded, like Mac OS: it is only called from the
desktop thread. The kernel's other threads (storage, USB) talk to it
through the event queue.

## Tests

`make test` runs five host test programs for the Toolbox:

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
  Font Manager, and drawing into a 1-bit `BitMap`.
