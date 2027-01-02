# File systems, settings and the serial loader (milestones 4, 7a and 7b)

## FAT32 driver
`src/kernel/fat.c` is a clean-room FAT32 implementation written from the
published on-disk format: boot sector/BPB, FSInfo, the FAT, 32-byte
directory entries and VFAT long file names.

| | |
|---|---|
| Reads | files, folders, long names (UTF-16 → UTF-8), 8.3 aliases, NT lower-case flags, volume label |
| Writes | create, overwrite, append, truncate, new folder, delete (files and empty folders) |
| Names | case-insensitive lookup; new names get LFN entries plus a unique `NAME~N.EXT` alias (the lowest free N, found in one pass over the folder) |
| Metadata | both FAT copies updated; FSInfo free count and next-free hint kept current |
| Limits | 512-byte sectors only (every SD card); no FAT12/16 or exFAT yet; file timestamps are the kernel's build time until there is a clock |

Metadata goes through the write-through block cache. Whole sectors of file
data go straight to the card in multi-block transfers. Each call takes the
volume's mutex. Directory entries are written as each call finishes, so
pulling the card loses at most the call in progress.

**Tested on the host** (`make test`, `tests/host/test_fat.c`): the driver
reads an image made by `tools/mksdimg.py --sample`, then writes, appends,
truncates, creates long-named files and folders, fills a folder past one
cluster and deletes. `fsck.fat -n` and mtools then check the result. The
same test also passes on a volume made by `mkfs.fat` and filled by
`mcopy`, so both directions agree with other systems.

## Peek (0.94)

With one item selected in a Finder window, the space bar (or **View ▸ Peek
at Item**) shows what it holds without opening a program: a picture; the
beginning of any file that reads as text, whatever its name says; what is
inside a folder or a disk; and for anything else its kind, size, date and
the program it opens in. An alias shows its original. The arrow keys go on
to the next item with the window still open, and the space bar or Escape
puts it away. (While you are typing a name to select an item, a space is
part of the name.) `files_peek` in `src/ui/files.c`.

## HFS and HFS Plus, read-only (milestone 7a)
`src/kernel/hfs.c` reads the classic Mac file systems. It is original code
written from the published formats: *Inside Macintosh: Files*, chapter 2
(HFS), and Apple Technical Note TN1150 (HFS Plus). It contains no Apple
code. It is a reimplementation, not emulation: no Mac OS code runs.

| | |
|---|---|
| Formats | HFS (Mac OS 8.0 and earlier); HFS Plus; HFSX (case-sensitive); HFS Plus inside an HFS wrapper (how Mac OS 8.1–9 formatted most disks) |
| Reads | folders; files' **data and resource forks**; Finder type, creator and flags; dates; volume name, size and free space |
| B-trees | catalog and extents overflow, with index levels of any depth; files with any number of extents (the first 3 or 8 in the catalog, the rest from the overflow file) |
| Names | HFS: Mac Roman. HFS Plus: UTF-16, including characters outside the BMP. Both become UTF-8. A `/` in a Mac name shows as `:`, as in Mac OS X |
| Lookup | case-insensitive for Latin, Greek and Cyrillic letters (HFSX: exact) |
| Never | writes. There is no write code at all |

How it finds things: catalog records are sorted by (folder ID, name), and
the name order uses Apple's case-folding tables. Ninefold does not copy
those tables. Instead, it searches only for the folder's *thread* record
(folder ID, empty name), which sorts first under any ordering, and then
walks that folder's items in order, comparing names itself. A lookup in a
folder of N items therefore costs O(N); that is fine for now.

Every node read from disk is checked: the offsets, key lengths, record
sizes, node numbers and extents must make sense. A damaged volume gives
an error, never a crash.

**Tested on the host** (`make test`, `tests/host/test_hfs.c`) against
images that other tools made or checked:

* `hfsplus.img` is made by `tools/mkhfsplus.py` (original) and passes
  `fsck.hfsplus -fn`; 7-Zip extracts the same contents. It holds resource
  forks, a decomposed `Café`, a name with `/`, a file in 20 extents (so it
  needs two extents-overflow records) and a folder of 2000 items (a
  three-level catalog B-tree).
* `hfsx.img`: `README` beside `readme`, Japanese and emoji names.
* `hfs.img` is made by **hfsutils** (`hformat`, `hcopy`, `hdel`), so
  independently of Ninefold. It has a Mac Roman name, a resource fork
  copied in as MacBinary, and a file spread over the holes left by
  deleted files.
* `wrapped.img` is made by `mkfs.hfsplus -w`.
* Then 300 randomly damaged copies each of the HFS Plus and HFS images
  are mounted, listed and read. Under AddressSanitizer and UBSan, none
  of them crashes or hangs.

Optional tools: hfsutils (`brew install hfsutils`) and `mkfs.hfsplus` /
`fsck.hfsplus` (Linux `hfsprogs`). Without them, those images are skipped.

## Mac files on FAT32 (milestone 7b)
FAT32 has no resource forks and no Finder info. Macs store them beside or
around the data in one of two published formats, and Ninefold reads both
(`src/kernel/macfile.c`, original code from *AppleSingle/AppleDouble
Formats for Foreign Files*, RFC 1740, and the MacBinary I/II/III
descriptions):

| Format | What it looks like on the card | Where it comes from |
|---|---|---|
| **AppleDouble** | `Name` (the data fork) and `._Name` (resource fork + Finder info) | **macOS writes these** whenever the Finder copies a Mac file to a FAT32 card; also `__MACOSX/` in zips, netatalk, unar |
| **MacBinary** I, II, III | one file, usually `Name.bin`: header, data fork, resource fork | downloads from classic Mac archives; `hcopy -m`; StuffIt, many tools |
| **BinHex** 4.0 (0.76) | one text file, `Name.hqx`: header and both forks, encoded as text | downloads from classic Mac archives (Info-Mac and others), mail and Usenet; `hcopy -b`; macutils' `binhex` |

The VFS presents either as one Mac file with two forks:

* `._` files are hidden; the item shows its type and creator (so an
  `APPL` file is an "Application", a `TEXT` file opens in the viewer),
  and its size counts both forks.
* Opening the **resource fork** reads it from the `._` file, or from
  inside the MacBinary file. The Resource Manager's `OpenResFilePath`
  uses it, so resources of Mac files on FAT32 can be read.
* Opening the **data fork** of a MacBinary file gives the data fork inside
  it, not the encoded file.
* Deleting a file also deletes its `._` file.
* The Finder's invisible flag hides a file.

MacBinary II and III are recognised by their CRC; MacBinary I has none,
so it is accepted only when the whole layout matches exactly (zero bytes
where the format has them, lengths that end the file). Only files named
`.bin` or `.macbin` are checked, so ordinary files, Pi firmware
included, are never unpacked by mistake. A damaged `._` file is ignored:
the file then shows as a plain file.

Clicking a Mac file that has no viewer (an application, say) shows its
type, creator, how it is stored and what its resource fork holds:

![An application with an AppleDouble resource fork](media/ninefold-m7b-appledouble.png)
![A MacBinary text document, unpacked](media/ninefold-m7b-macbinary.png)

To put Mac files on the card from your Mac: copy them in the Finder (macOS
writes the `._` files itself; don't run `dot_clean` on the card, which
would merge them away again). From a classic Mac archive, `.bin` files can
be copied as they are. `tools/macfile.py` writes both formats from the
command line.

**Tested on the host** (`make test`, `tests/host/test_vfs.c`, linking the
real VFS, FAT32, HFS and partition code) on a FAT32 volume made by
`mkfs.fat` and `mcopy` (`tests/host/mk_mac_tests.py`):

* `tools/macfile.py`'s output is first checked by other implementations.
  genisoimage builds an HFS volume from its plain AppleDouble and MacBinary
  II/III files, and hfsutils reads the right types, creators and forks
  back. unar reads its macOS-layout `._` files (in a zip, under
  `__MACOSX/`) the same way. (genisoimage itself cannot take the macOS
  layout: its reader copies the 3810-byte Finder info entry into a
  32-byte structure and aborts.)
* The volume also holds an AppleDouble file written by **unar** and a
  MacBinary file written by **hfsutils**, so the reader is tested on other
  writers' files, not only its own.
* Lookups, listings, both forks, seeking within a fork, delete, invisible
  files, look-alikes that must stay plain (`firmware.bin`, a damaged `._`
  file), and the three kinds of disk image on that volume.
* 15000 damaged AppleDouble and MacBinary headers: each is rejected, or
  accepted with forks that lie inside the file. 2000 random `.bin`-like
  files are never taken for MacBinary I.

Optional tools: dosfstools and mtools (needed for this test), unar
(`brew install unar`), hfsutils, genisoimage (Linux). Each check is
skipped, with a note, when its tool is missing.

Since 0.75, AppleSingle files (one file holding both forks and the
Finder info) are offered too, like MacBinary: a file whose name ends in
`.as` or `.applesingle` and has AppleSingle's header is shown with its
type, creator and both forks, read-only, and copying it writes a plain
file with a `._` file beside it (without the `.as`). An AppleDouble
header in such a file is not taken for AppleSingle, nor the other way
round.

Since 0.76, BinHex 4.0 files (`.hqx`) are offered the same way
(`src/kernel/macfile.c`, original code from RFC 1741's description of
the format). A BinHex file is text, so its forks can't be read in place:
listing a folder decodes only the header (name, type, creator, fork
lengths, checked by its CRC); opening a fork decodes the file up to the
end of that fork into memory and checks the fork's CRC, so a damaged
fork can't be opened (`E_BADFS`) rather than being read wrong. Anything
before the line "(This file must be converted ..." is skipped, so mail
and news headers may be left in; line ends may be LF or CRLF. Forks are
limited to 64 MB each. `make test` reads BinHex files written by
macutils' `binhex` (runs of bytes and 0x90s, also read back by unar) and
by hfsutils (`hcopy -b`), one with mail headers, one damaged, and 3000
damaged copies of each. StuffIt archives (`.sit`) are not read.

Since 0.76.2 the last BinHex file opened is kept decoded (both forks,
up to 24 MB, matched by path, size and a fingerprint of its text), so a
program reading its resource fork after its data fork, or opening it
again, doesn't decode it again; decoding itself is about twice as fast
(a CRC table, bigger reads). Duplicate and Make Alias name the new item
after the shown name ("Aura copy", not "Aura.hqx copy").

Since 0.76.1 the Finder leaves the format's extension off the name it
shows (`Aura.hqx` is "Aura", as is `Aura.bin` or `Aura.as`), in its
windows, on the desktop, in Recent Items and in the menu bar while the
program runs; renaming one keeps the extension on the card
(`vfs_wrap_ext_len`). A plain file that merely ends in `.bin` keeps its
whole name.

Not yet: `__MACOSX/` folders from zips unpacked elsewhere are
shown as they are; writing resource forks.

## Finder windows with icons (milestone 7c)
The Files window now shows icons, like a Finder window. **View ▸ as Icons**
and **View ▸ as List** switch between a grid of 32×32 icons and a list
with small icons, name, size, kind and date. The choice is saved as
`finder.view` in `settings.txt`. A click selects an item. A double-click,
**File ▸ Open** (⌘O) or Return opens it.

Where each icon comes from, in the order the Finder uses
(*Inside Macintosh: Macintosh Toolbox Essentials*, ch. 7):

1. **The file's own icon**: if its Finder flags have `kHasCustomIcon`
   (0x0400), the icon family with ID −16455 in its resource fork.
2. **An application's bundle**: an application's resource fork holds a
   `'BNDL'` that maps its file types (through `'FREF'` resources) to icon
   families. An application gets its `APPL` icon from its own bundle. A
   document gets its icon from the bundle of its creator application,
   wherever on the mounted volumes the **desktop database** (7d, below)
   found it.
3. **A generic icon** from Ninefold's ROM: document, folder,
   application, hard disk (HFS volumes), SD card (FAT32 volumes), text,
   picture, disk image, enclosing folder and kernel.

The resource forks come from HFS volumes, AppleDouble `._` files and
MacBinary files (7a and 7b), so a classic Mac application copied from a
Mac shows its own icon.

Icon families are decoded by `src/toolbox/icons.c`: `'ICN#'` (1-bit icon
and mask), `'icl4'` and `'icl8'`, using the deepest one present
(*Inside Macintosh: More Macintosh Toolbox*, ch. 5). The 4-bit and 8-bit
colours are the Mac's standard colour tables as published in *Inside
Macintosh: Imaging With QuickDraw*; the 8-bit table is computed (a 6×6×6
colour cube plus ramps). A selected icon is drawn darkened, its name
white on black.

**Provenance.** The code is original, written from the published formats.
The generic icons are **original artwork** drawn in `tools/icons.py`, not
copies of Apple's icons; they use the standard resource IDs (−4000
document, −3999 folder, −3996 application, −3995 hard disk; 9000 up are
Ninefold's own) so the lookup works like the Mac's.

**Tested** by `tests/host/test_icons.c`: the colour tables against their
published entries; every ROM icon and test families in all three depths
against pixels decoded independently in Python
(`tests/host/mk_icon_tests.py`); one-deep and chain lookups; bundles with
several types; missing and truncated bundles; and 300 randomly damaged
bundles under AddressSanitizer. The test card has a *Sample App* with a
bundle, a document of its own, and a file with a custom icon.

Small icons (0.75): a family's own 16 x 16 images are used where it has
them: `'is32'` with its mask `'s8mk'`, else `'ics8'` or `'ics4'` with
`'ics#'`. The list view and other small icons fall back to the large icon
at half size. (Icon positions, dragging icons and *Clean Up* came in
milestone 7e.)

![Icons from a bundle, a custom icon and generic icons](media/ninefold-m7c-icons.png)
![The list view with small icons](media/ninefold-m7c-list.png)

## The desktop database (milestone 7d)
A Mac's Finder keeps a *desktop database* on each volume: which
applications are there, and the icons their bundles give documents. That
is how a document finds its application's icon from any folder, and how
the Finder knows which application opens it. Ninefold builds its own,
in `src/toolbox/desktopdb.c`:

* **Scanning.** Every mounted volume is walked folder by folder, about
  10 ms at a time between events, so the desktop stays responsive. Disk
  images mounted later are scanned too. Each application found (Finder
  type `APPL`) is recorded by its creator, with the file types its
  `'BNDL'`/`'FREF'` give icons. The serial console reports each volume:
  `desktop: /NINEBOOT: 6 folders, 1 application`.
* **Limits.** Folders whose names start with `.` and invisible folders
  are skipped. At most 24 levels deep, 8192 folders per volume, 4096
  items per folder and 256 applications. What is left out is counted.
* **Finding.** `dt_get_appl` finds the application for a creator,
  preferring one on the same volume as the document. `dt_get_icon` finds
  the icon any such application's bundle gives a file type. Before using
  an entry, it checks the application is still there, and forgets it if
  not; another copy then takes over. Decoded icons are cached.
* **In the Finder window.** Documents get their application's icon as
  soon as the scan finds it; the window updates by itself. Opening a
  document says whose it is: *A document of "Sample App" (NFSD).*
  **File ▸ Get Info** with Option held shows how many applications are known.

**Provenance.** The calls are modelled on the Desktop Manager's
`PBDTGetAPPL` and `PBDTGetIcon` (*Inside Macintosh: Files*, ch. 9), but
they are Ninefold's own calls, not that API. The database is Ninefold's
own and lives in memory. It does **not** read or write the Finder's
`Desktop DB` / `Desktop DF` files: Apple did not publish their format,
and Ninefold does not reverse-engineer it.

**Tested** by `tests/host/test_desktopdb.c` through the real VFS and
Resource Manager, on the test volume's `Desktop/` folder and the HFS
images: applications nested several folders deep, in AppleDouble and
MacBinary, with no bundle, a blank creator, or a damaged resource fork;
one hidden and one too deep (both skipped); two copies of one
application with different icons (the nearer wins; deleting it hands
over to the other, past the cache); volumes mounted after a scan;
preferring a volume; and an application written by hfsutils on a
classic HFS disk. It runs under AddressSanitizer without leaks.

Not yet: saving the database between boots (it is rebuilt at each
start; a card with thousands of folders takes a little while), comments
(`PBDTGetComment`), and noticing applications added while running other
than in the folder shown.

![Documents away from their application get its icon](media/ninefold-m7d-documents.png)

## Moving files and placing icons (milestone 7e)
Icons in a Finder window now stay where they are put, and dragging them
moves files.

* **Renaming and moving on FAT32** (`fat_rename`, `src/kernel/fat.c`).
  The file's new directory entry is written first (with its long name),
  then the old one is marked deleted, so the file's attributes, times,
  clusters and size carry over unchanged. A moved folder's `..` entry is
  updated. A folder cannot be moved into itself or a folder inside it,
  and a name already taken is refused (a change of case only is
  allowed). `vfs_rename` moves a file's AppleDouble `._` file with it.
  Moving to another volume is a copy (milestone 7f, below). HFS volumes
  are read-only.
* **Where an icon goes.** In order: where the user put it in Ninefold;
  else where a Mac put it, read from the Finder info's `fdLocation` /
  `frLocation` (in AppleDouble, MacBinary or on HFS); else the first
  free place on the grid, in name order, as the Finder places new items.
  Positions that make no sense (negative, or beyond 4000) are ignored.
* **`ninefold/positions.txt`.** Ninefold does not write Finder info yet,
  and HFS volumes are read-only, so the places the user gives are kept in
  a text file of Ninefold's own on the boot card: one `h v path` line per
  item, at most 4096 (the oldest go first). It works for every volume
  and leaves nothing in the folders themselves. When an item is moved,
  its place is forgotten (it gets a new one in its new folder), and what
  is inside a moved folder keeps its places. If the file cannot be
  written, positions are kept until restart and the window says so.
* **Dragging.** Pressing on the selected icon and moving the mouse a few
  pixels drags its gray outline (`DragGrayRgn`). Dropped on a folder, or
  on "Enclosing Folder", the file moves there: *Moved "Mac Note.bin" to
  "NINEBOOT".* Dropped elsewhere in the window, the icon stays there.
* **View ▸ Clean Up** moves each icon to the nearest free place on the
  grid, top-left icons first, and saves the places.

**Provenance.** The behaviour follows the Finder as described in Apple's
user documentation. `fdLocation` and `frLocation` are read at the
offsets *Inside Macintosh: Files* gives for `FInfo` and `DInfo` (in
MacBinary at header offsets 75 and 77). `positions.txt` is Ninefold's
own format. The code is original: no Finder code is used or copied.

**Tested** by `tests/host/test_fat.c` (renames, moves between folders,
folders into folders, case changes and every refusal, checked with
`fsck.fat` and read back with mtools), `tests/host/test_vfs.c` (sidecars
moved with their files, a stale `._` file replaced, other volumes and
HFS refused, Finder locations read from AppleDouble, MacBinary and HFS
Plus), and `tests/host/test_iconpos.c` (saving and reading back, moves,
deletes, a damaged file, the limit). In QEMU: Sample App opens at the
place its Finder info gives; a dragged icon keeps its place after a
restart; Clean Up; and dragging a file onto "Enclosing Folder".

![Dragging an icon](media/ninefold-m7e-drag.png)

![After View > Clean Up](media/ninefold-m7e-clean-up.png)

![A file dragged onto "Enclosing Folder"](media/ninefold-m7e-move.png)

## Copying between volumes (milestone 7f)
Dragging an icon onto the card's icon on the desktop copies it to the
top level of the card, from any volume: a Mac disk image, an HFS
partition, or another FAT volume. An item already on the card is moved
there instead, as the Finder does within one disk.

* **What is copied** (`vfs_copy`, `src/kernel/vfs.c`): the data fork,
  and, when there is any, the resource fork and Finder info (type,
  creator, Finder flags, the icon's place) in a `._` AppleDouble file
  beside it, as macOS stores Mac files on FAT. Folders are copied with
  everything inside them. A MacBinary file is unpacked on the way:
  `Note.bin` becomes `Note` and `._Note`.
* **Names.** Characters FAT names cannot hold (`/ \ : * ? " < > |` and
  control characters) become `_`; a trailing dot or space becomes `_`.
  HFS shows `/` in a name as `:`, so "Either/Or" arrives as "Either_Or".
  Inside a folder, two names that become the same (on a case-sensitive
  HFSX disk, "README" and "readme") are kept apart as "readme 2".
* **Before it starts** the whole copy is measured: if it would not fit,
  it is refused ("disk full") and nothing is written. Forks of 4 GB or
  more are refused ("too big for FAT32"). If a copy fails part way,
  what was written is removed again.
* **Progress** shows in the strip under the window's title as a percentage. The
  desktop waits for the copy to finish.
* **The `._` file** is a plain version 2 AppleDouble file (RFC 1740)
  with two entries, Finder info and resource fork, the layout Apple's
  developer note describes. macOS writes a longer Finder info entry
  (with extended attributes after it); both are valid, and Ninefold
  reads both.

Writing many files into one folder showed that the FAT driver looked
for a free `NAME~N` alias by scanning the folder once per N, which made
a folder of 2000 similar names take over a minute to fill on the host.
It now finds the lowest free N in one pass.

**Provenance.** Original code. The AppleDouble format is from Apple's
published "AppleSingle/AppleDouble Formats for Foreign Files" developer
note (RFC 1740). Copying onto a disk's icon follows the Finder's
behaviour as Apple's user guides describe it; no Finder code is used.

**Tested** by `tests/host/test_vfs.c`: files and folders copied from
HFS Plus, classic HFS and HFSX images and from the FAT volume itself,
with both forks checked byte for byte; 2000 files in one folder; an
empty folder; names FAT cannot hold; a name taken; MacBinary unpacked;
progress counted; a folder into itself refused; copies of a 16 MB image
until the volume is full (the last refused before it starts, taking no
space). `fsck.fat` checks the volume afterwards, and
`tests/host/check_copies.py` reads the copies with mtools and compares
the `._` files with what `tools/macfile.py` writes for the same Finder
info. In QEMU: the sample card's "Mac Disk.img" (an original HFS Plus
image) is opened and its "Goodies" folder dragged to the card's icon;
after a restart the copied document still shows its application's icon.

![Dragging a folder from a Mac disk image onto the card](media/ninefold-m7f-copy.png)

![The copied folder on the card, its document's type and creator kept](media/ninefold-m7f-copied.png)

## The Bin, Duplicate, renaming and replacing (milestone 7g)
* **The Bin.** Drag an icon onto the Bin on the desktop, or choose
  File ▸ Move to Bin, and it moves into a hidden `.Bin` folder at the top
  of its own volume (the Finder keeps a hidden folder for its Trash on
  each disk in the same way). Nothing is copied, so it is quick and
  takes no space. A name already in the Bin gets a number: "Notes 2".
  The Bin's icon fills with paper while anything is in it, also after a
  restart. Double-click the Bin to see what is in it; drag something
  out to keep it. Only writable FAT32 volumes have a Bin: HFS volumes
  and disk images are read-only.
* **Special ▸ Empty Bin...** asks first ("The Bin contains 3 items. Are
  you sure you want to permanently remove them?") and then deletes
  everything in every volume's Bin, folders with what is inside them,
  and their `._` files (`vfs_delete`, `src/kernel/vfs.c`).
* **File ▸ Duplicate** (⌘D) copies the selection into the same folder
  as "Name copy", then "Name copy 2", and so on, resource fork and
  Finder info included (`vfs_copy` with a name). The copy takes the next
  free place among the icons and is selected; the original keeps its
  place.
* **Renaming.** Press Return, or click the name of a selected item once
  more after a moment, and the name becomes editable (a TextEdit field
  over the label, all selected). Return or a click elsewhere renames;
  Escape keeps the old name. A name that is taken is refused with a
  message in an alert; "/" and ":" are refused too. The icon
  keeps its place, and the `._` file is renamed with it.
* **Replace?** Moving or copying onto a name that is already taken asks
  "An item named "Read Me" already exists in this location. Do you want
  to replace it with the one you are copying?" Replace deletes the old
  item first; Cancel leaves both as they were. A folder cannot be
  replaced by something inside it.

**Provenance.** Original code. The behaviour follows the Finder as
Apple's user documentation describes it (Mac OS 8 and 9 Help, "Mac OS 9
Finder" user guides): Move to Trash, Empty Trash with a confirmation,
Duplicate naming "copy", renaming by Return or by clicking a selected
name, and the replace alert. Ninefold calls it the Bin and uses its own
wording and art; no Finder code or resources are used.

**Tested** by `tests/host/test_vfs.c`: a duplicated file deleted with
its `._` file, freeing exactly their clusters; a folder of many files
deleted; `fsck.fat` clean afterwards; deleting the volume itself, an HFS item or
something missing refused; a copy under a new name; a name FAT cannot
hold refused. `tests/host/test_menus.c` checks the new File menu and
⌘D. In QEMU: README.TXT dragged onto the Bin, the Bin window opened, the
Bin still full after a restart, Empty Bin's alert confirmed and the
`.Bin` folder then empty (checked with mtools and `fsck.fat`); Duplicate
and a rename typed over the serial console (and a rename to a taken
name refused); "Read Me" copied from a Mac disk image to the card twice,
the second time replacing the first, leaving one "Read Me" and one
`._Read Me`.

![The Bin window, and the Bin full on the desktop](media/ninefold-m7g-bin.png)

![Empty Bin asks first](media/ninefold-m7g-empty.png)

![Renaming a duplicate in place](media/ninefold-m7g-rename.png)

![Copying onto a name that is taken](media/ninefold-m7g-replace.png)

## Disk images
Click a disk image file in the Files window and it is mounted, read-only,
as one more volume. That works for any image on a FAT32 or HFS volume:

| Image | Recognised by |
|---|---|
| raw HFS / HFS Plus volume (`.img`, `.dsk`, `.hfs`, `.iso`, `.toast`...) | the volume signature at byte 1024 |
| **DiskCopy 4.2** (`.image`, `.dc42`; floppy and small disk images) | its 84-byte header: name, data size, tag size, `0x0100` |
| a whole disk with an **Apple partition map** (CD-ROMs, hard disk images) | the map; each `Apple_HFS` partition becomes a volume |

Not yet: compressed DiskCopy 6 (NDIF) and UDIF `.dmg` images, which are
read-only compressed formats; for now, convert them on a Mac with
`hdiutil convert in.dmg -format UDTO -o out` (gives a raw `.cdr`; rename
it to `.img`). HFS partitions on the SD card itself are mounted at boot,
after the FAT32 ones.

## Volumes and paths (`src/kernel/vfs.c`)
Every FAT32 and HFS partition on the card, and every mounted image, has
its volume name as the first part of a path:

```
/NINEBOOT/ninefold/settings.txt
/boot/ninefold/settings.txt          "/boot" = the first FAT32 volume
/Macintosh HD/System Folder/Finder   an HFS volume (read-only)
```

Two volumes with the same name become "Name" and "Name 2". The VFS gives
the rest of the system one interface for both kinds: listing (name,
folder flag, both fork sizes, type and creator, date, invisible flag),
open/read/seek on either fork, and whole-file reads. The Resource
Manager's `OpenResFilePath` uses a file's **resource fork** on HFS, and
the whole file (as the ROM and System files are stored) on FAT32.

## Write safety
A volume is **read-only** unless its root contains the file
`ninefold/allow-writes` (any content). On a card you don't want this
experimental kernel to touch, just don't create that file. Ninefold will
read it and never write it. `mksdimg.py --sample` creates the file in test
images. On a real card:

```sh
mkdir -p /Volumes/NINEBOOT/ninefold
echo yes > /Volumes/NINEBOOT/ninefold/allow-writes
```

## System resources
`/boot/ninefold/System.rsrc` holds the fonts (and, later, menus, dialogs
and other system resources). `make install` copies it; see
[TOOLBOX.md](TOOLBOX.md). Without it the desktop keeps the built-in font.

## Settings and desktop picture
`/boot/ninefold/settings.txt` holds `key = value` lines; `#` starts a
comment. Comments and unknown keys are kept when Ninefold saves the file.

| Key | Value |
|---|---|
| `desktop.color` | `RRGGBB` hex, e.g. `6670b4` |
| `desktop.picture` | path relative to `/boot` (`ninefold/Desktop Pictures/Ninefold.jpg`) or full (`/VOL/x.jpg`) |
| `desktop.picture.mode` | `fill`, `tile`, `center`, `none` or `living` ([DESKTOP.md](DESKTOP.md)) |

*Fill* scales the picture (smoothly) to cover the whole screen, cropping
what doesn't fit; a picture the size of the screen (1024×768) is shown
as it is. Pictures are **JPEG** or uncompressed **BMP** files:
- JPEG: baseline, extended (12-bit tables) or progressive, Huffman
  coded, greyscale, YCbCr or RGB, any chroma subsampling, with restart
  markers; up to 8192×8192. Arithmetic-coded, lossless and CMYK JPEGs
  are refused. The decoder is Ninefold's own (`src/gfx/jpeg.c`),
  written from ITU-T T.81 in integer arithmetic.
- BMP: 1, 4, 8, 24 or 32 bits per pixel, up to 4096×4096.

The sample card has the ten desktop pictures of the Appearance themes
in `ninefold/Desktop Pictures` ([APPEARANCE.md](APPEARANCE.md)).

## In the desktop
* **Double-click the SD card icon** to open the volume, as icons or a
  list (see above). Open a folder to go into it, *Enclosing Folder* to go
  back, a text file to read it, a picture (`.jpg`, `.bmp`) to view it, a disk image to
  mount it. *All Volumes* at a volume's top goes to **Volumes**, the list
  of everything mounted.
  On HFS, the kind comes from the Finder type (`TEXT`, `APPL`) and the
  size counts both forks, as the Finder does.
* Names are drawn in Mac Roman, the fonts' character set. Accents become
  the precomposed letter (HFS Plus stores `é` as `e` + `◌́`); characters
  Mac Roman lacks (Japanese, emoji) show as `?` until there are fonts
  for them.
  The picture viewer has a *Use as Desktop Picture* button.
* **File ▸ New Folder** creates "untitled folder" in the open folder.
  **File ▸ Get Info** tells about an item or a disk; with Option held, about the card. **File ▸
  Duplicate**, **File ▸ Move to Bin**, **Special ▸ Empty Bin** and Return
  to rename are described in the milestone 7g section.
* **Items on the desktop (0.69).** Drop files or folders on the desktop
  itself and they stay there, as on a Mac: the Finder keeps them in a
  folder called `Desktop Folder` at the top of the boot card (made the
  first time something is dropped), which the card's window does not
  list, and shows them by name in columns to the left of the disks.
  From the boot card they move there; from another disk they are copied.
  Programs' drags dropped on the desktop leave their files and text
  clippings there too. Double-click an item (or File ▸ Open) to open it;
  drag it into a window, onto a folder on the desktop, to a disk, to the
  Bin, or into a program's window. File ▸ Move to Bin and
  Command-Delete work on a desktop item selected; Put Away brings it
  back from the Bin. The desktop is read again every two seconds, so
  files a program saves there appear. At most 40 are shown. Since
  0.69.1 an item stays where it was dropped or dragged on the desktop
  (kept in `ninefold/positions.txt`, as windows' icons are); items put
  there by programs take the first free places by the disks.

![Porter's crate dropped on the desktop: its two files there](media/ninefold-069-desktop-items.png)
* **System menu ▸ Desktop Settings...** has colour swatches and the
  picture mode (none, tile, centre, fill), with a live preview. Changes save to `settings.txt` straight
  away; if the volume is read-only it says so in red.

![File browser](media/ninefold-m4-files.png)
![Picture viewer](media/ninefold-m4-viewer.png)
![Desktop Settings with a centred picture](media/ninefold-m4-settings.png)
![Desktop Settings with a JPEG filling the screen (0.48)](media/ninefold-desktop-fill.png)
![Volumes: the card, a raw HFS Plus image, a DiskCopy 4.2 HFS image and a partitioned image](media/ninefold-m7a-volumes.png)
![A classic HFS volume from a DiskCopy 4.2 image](media/ninefold-m7a-classic-hfs.png)
![An HFSX volume: case-sensitive names, and characters the font lacks](media/ninefold-m7a-hfsx.png)

## Serial kernel loader
Every boot prints `NINEFOLD-LOADER-READY` on the serial port and listens
for a fifth of a second. `tools/sendkernel.py` answers with a new kernel, which
replaces the running one **for that boot only** (the SD card is not
touched). The tool then stays on as a serial console, and your keys drive
the desktop. Quit with Ctrl-].

```sh
make send PORT=/dev/cu.usbserial-XXXX          # then reset/power on the Pi
make send PORT=/dev/cu.usbserial-XXXX BAUD=921600   # faster, if your adapter can
```

At 115200 baud a 100 KB kernel takes about 9 s; at 921600, about 1 s.

Protocol (little-endian): host sends `"NFLD"` + size + CRC-32 + baud (0 =
keep 115200). The Pi replies `OK`, receives the image into RAM at 256 MB
and checks the CRC. It then replies `GO` and jumps to a small
position-independent stub (`src/arch/aarch64/chainload.S`). The stub
copies the image to 0x80000 and enters it with the original DTB pointer.
On any error the Pi replies `ERR ...` and boots normally.

`make LOADER_WAIT_MS=0` builds a kernel without the wait. Run `make clean`
first when changing it.

**Tested in QEMU** over a TCP serial port: a chainloaded kernel boots to
the desktop with all four cores; a corrupted transfer is refused with
`ERR crc` and the boot continues.

## Not yet
* Writing to HFS volumes (not planned soon: FAT32 is the read-write disk).
* HFS Plus journals are not replayed. A volume that was not cleanly
  unmounted may show the state before its last changes.
* The HFS Plus attributes file (extended attributes) and hard-link and
  alias resolution.
* Compressed disk images (NDIF, UDIF `.dmg`).
* exFAT. Dragging to the desktop, or into a folder of another volume
  (copies go to the card's top level for now); copying in the
  background; Undo; putting an item back from the Bin where it was.
* Writing icon positions into Finder info (they go to `positions.txt`).
