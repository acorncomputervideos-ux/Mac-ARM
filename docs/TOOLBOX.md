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
| 6b | QuickDraw: GrafPorts, regions, clipping, patterns, pen, lines, text through ports, CopyBits | next |
| 6c | Event Manager, Window Manager, Menu Manager (from 'MENU' resources) | |
| 6d | Control Manager, Dialog Manager ('DLOG'/'DITL'), Alerts; the desktop shell rebuilt on top | |

## Guest memory

Classic applications all share one **32-bit, big-endian** address space
and read and write Toolbox data structures directly. Ninefold therefore
keeps every structure that applications can see in *guest memory*, in the
exact Mac layout:

- `toolbox_init()` reserves 32 MB of RAM at boot. Guest address 0 is its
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

## Threading

The Toolbox is single-threaded, like Mac OS: it is only called from the
desktop thread. The kernel's other threads (storage, USB) talk to it
through the event queue.

## Tests

`make test` runs three host test programs:

- `test_memory`: directed checks, then 400,000 random operations against a
  shadow model in a roomy zone and a tight one, which exercises purging and
  out-of-memory. Zone consistency is checked after every step.
- `test_resource`: two resource files made with `tools/rsrc.py`, covering
  chain order, overrides, names, indexing, purging and reloading,
  attributes, `SetResLoad`, detach and close, and a corrupt file.
- `test_fonts`: family lookup and strike selection. It also draws every
  ASCII character of each font and compares the pixels with the BDF
  source.
