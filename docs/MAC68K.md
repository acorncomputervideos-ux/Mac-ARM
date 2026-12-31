# Classic 68k applications (milestones 8b to 8k)

Ninefold runs small classic Macintosh applications written for the 68k:
programs whose code is in `'CODE'` resources, the format used from the
first Mac to Mac OS 9. It runs them with its own 68k interpreter, as a
68040 since 0.56
([M68K.md](M68K.md)) and answers their Toolbox calls with its own
Toolbox ([TOOLBOX.md](TOOLBOX.md)). The Finder launches them like native
applications, and they run alongside them.

![Hello 68k running in QEMU, launched from the Finder](media/ninefold-m8b-hello68k.png)

![Jotter's Save dialog in QEMU](media/ninefold-m8c-jotter.png)

![Jotter's About box, with its 'PICT', in QEMU](media/ninefold-m8d-about-picture.png)

![Almanac, built with Retro68, in QEMU: a List Manager list, a double-clicked month](media/ninefold-m8e-almanac.png)

![Swatches in QEMU: its Colour menu drawn by its own 'MDEF', its slider by its own 'CDEF'](media/ninefold-m8f-swatches.png)

![Interest in QEMU: a loan worked out with SANE](media/ninefold-m8g-interest.png)

![Gazette in QEMU: dates, sorting, the Process Manager, the clipboard and more (8i)](media/ninefold-m8i-gazette.png)

![Plotter in QEMU: values and a Mandelbrot set worked out with 68881 instructions](media/ninefold-m8h-plotter.png)

![Courier in QEMU: Apple events, and a document the Finder opened while it ran (8j)](media/ninefold-m8j-courier.png)

![Telegraph and Courier in QEMU: a ping answered across applications, and a note with its sender's name (8k)](media/ninefold-m8k-telegraph.png)

Since 8c they can use files: the File Manager, the Resource Manager's
open-by-name calls, Standard File's Open and Save dialogs, and documents
opened from the Finder ([Files](#files)). Jotter, a small text editor,
shows it. Since 8d they can also write resources (Jotter keeps each
document's window position and selection in a `'JSTA'` resource in the
document's resource fork) and use QuickDraw pictures (Jotter's About box
shows a `'PICT'`).

Since 8e, applications built with [Retro68](https://github.com/autc04/Retro68),
an open-source GCC toolchain for classic Macs, run too: Retro68's own
samples (Hello World in C and C++, the dialog sample, both raytracers)
and Almanac, an original sample that uses the new List Manager
([Retro68](#applications-built-with-retro68)). 8e also added the List
Manager (`Pack0`), the QuickDraw calls that were missing (`CopyMask`,
`GetPixel`, `Get`/`SetPenState`, `MapRect` and the other mapping calls)
and some Toolbox utilities (`Munger`, `SecondsToDate`, `DateToSeconds`),
all in [TOOLBOX.md](TOOLBOX.md).

Since 8f, an application's own definition procedures are called: 68k
window (`'WDEF'`), control (`'CDEF'`) and menu (`'MDEF'`) definitions
draw and hit-test their windows, controls and menus
([Definition procedures](#definition-procedures)), and Swatches, an
original Retro68 sample, uses a menu and a control definition of its own.
`NewWindow` and `NewDialog` now make black-and-white `GrafPort`s, as on a
Mac, and only `NewCWindow` and the colour calls make `CGrafPort`s.

Since 8g, applications can use floating point the way 68k Macs without
an FPU did: through SANE, the Standard Apple Numerics Environment
(`_FP68K`, `_Elems68K`, and `_Pack7`'s decimal conversions). Ninefold's
SANE is its own clean-room code, described with its tests and its
uncertainties in [SANE.md](SANE.md). Interest, an original Retro68
sample, works out loans with it.

Since 8h, they can also use floating point the way 68k Macs with an FPU
did: the interpreter has a 68881/68882 coprocessor
([M68K.md](M68K.md#the-floating-point-coprocessor-milestone-8h)), its
own code on the same arithmetic as SANE, and `Gestalt` and
`SysEnvirons` report it. Plotter, an original Retro68 sample compiled
with `-m68881`, draws a Mandelbrot set with it.

Since 8j, they can use Apple events: the Apple Event Manager (`_Pack8`)
builds, reads and sends descriptors, lists, records and events, and an
application that says in its `'SIZE'` resource that it takes high-level
events is sent the required ones. It gets Open Application when it starts,
Open Documents for the documents it was opened with, and Open Documents
again when one of its documents is opened in the Finder while it runs.
Courier, an original Retro68 sample, shows it ([Apple events](#apple-events-milestones-8j-and-8k)).

Since 8k, applications send Apple events to each other and to the
Finder, and wait for the replies while the others run. The Finder opens
the documents an application asks it to, and Restart and Shut Down ask
applications to quit with Apple events. Telegraph, an original Retro68
sample, sends events to Courier and to the Finder.

This is a start, not a complete 68k Mac. Applications that keep to the
parts listed below run; most commercial software uses more (printing,
sound, a floating-point unit) and will stop with a message that says what it
was missing. See [Limits](#limits).

## What is whose

| Part | What it is |
|---|---|
| `src/m68k/` | Ninefold's own 68000/68020/68040 interpreter, written from Motorola's manuals (8a; the 68040 since 0.56). |
| `src/mac68k/dispatch.c` | Ninefold's own A-trap dispatcher, Segment Loader and low memory. |
| `src/toolbox/` | Ninefold's own clean-room Toolbox, written from *Inside Macintosh*. The 68k programs call it. |
| `tools/traps68k.py` | The trap table: trap numbers and Pascal calling conventions, from *Inside Macintosh*. Generates the dispatcher's tables and the SDK's headers and glue. |
| `src/toolbox/filemgr.c` | Ninefold's own File Manager, written from *Inside Macintosh: Files*, on its VFS (8c). |
| `src/toolbox/stdfile.c` | Ninefold's own Standard File dialogs (8c). |
| `sdk68k/`, `tools/link68k.py`, `tools/m68kfix.py`, `tools/m68kspill.py` | Ninefold's own small SDK for building 68k applications from C with clang. |
| `apps68k/hello/`, `apps68k/jotter/` | Hello 68k and Jotter, original sample applications. |
| `src/sane/` | Ninefold's own SANE (`Pack4`, `Pack5`), written from Apple's published description of it (8g, [SANE.md](SANE.md)). |
| `apps68k/retro68/` | Almanac (8e), Swatches (8f), Interest (8g), Plotter (8h), Gazette (8i), Courier (8j) and Telegraph (8k), original sample applications for Retro68, and the make rules that build them. |

**Retro68 is not part of Ninefold.** It is a separate open-source
project (GPL; its runtime libraries have their own licences) that you
build yourself if you want it. Ninefold doesn't include it, any part of
it, or any application built with it. The sources of Almanac, Swatches, Interest, Plotter, Gazette, Courier and Telegraph
are Ninefold's own and use only Retro68's Multiversal Interfaces, which are open,
never Apple's Universal Interfaces.

**No Apple code is involved.** Ninefold does not contain, load or need an
Apple ROM, System file or any other Apple software, and nothing here was
derived from Apple's ROM code. Trap numbers, calling conventions,
resource formats and low-memory addresses are interface facts documented
in *Inside Macintosh*; using them is what lets an existing application's
calls arrive in the right place. There is no emulation of Apple's
hardware either: the 68k code sees memory and traps, not a Mac II's
chips.

The applications you run are your own business. Ninefold doesn't come
with any Apple software or third-party 68k applications, and you should
only run software you have the right to use.

## How it works

1. **Launching.** The Finder treats a file as an application if its type
   is `APPL` and either its data fork is a native AArch64 ELF image
   ([NATIVE.md](NATIVE.md)) or its resource fork has `'CODE'` 0. On the
   FAT32 card the resource fork and type come from the `._` AppleDouble
   file macOS writes beside it; on an HFS disk or image they are the
   file's own.
2. **The A5 world.** `mac68k_load` reads `'CODE'` 0 (the sizes above and
   below A5 and the jump table) and allocates, in one block in the
   program's own heap (see [Memory](#memory-r3)): a 64 KB 68k stack, the application's globals below A5, and the
   area above A5 with the jump table at A5+32. `(A5)` points at
   `qd.thePort` once the program calls `InitGraf`.
3. **The Segment Loader.** The program starts at its first jump table
   entry, which is `MOVE.W #seg,-(SP); _LoadSeg`. `_LoadSeg` loads and
   locks the `'CODE'` segment, rewrites every jump table entry it owns to
   `JMP` into the loaded code, and continues there. Calls between
   segments go through the jump table, as on a Mac. Only the classic
   "near" jump table is read; segments in the far-model format stop the
   application with a message.
4. **Traps.** Every A-line instruction ($Axxx) is a call to the Toolbox
   or the Operating System. The interpreter hands it to the dispatcher:
   * *Toolbox traps* ($A800 to $AFFF) take Pascal-convention parameters
     from the stack. The dispatcher reads them (Booleans in the high
     byte, `Point`s as one long, `VAR` parameters as guest addresses),
     calls the native routine, writes the result where the caller left
     room for it, and pops the parameters. 316 traps are generated from
     the table in `tools/traps68k.py`; 32 of them, which need more than
     moving parameters about (callbacks, the Segment Loader, `InitGraf`),
     are written by hand.
   * *OS traps* ($A000 to $A0FF) use registers (A0, A1, D0) and return a
     result code in D0. Memory Manager, events, dates, strings, trap
     addresses, `Gestalt` and `SysEnvirons` are there.
   * `NGetTrapAddress`/`SetTrapAddress` work: each trap has a stub in low
     memory, and a 68k routine can be installed in place of a trap.
   * Callbacks: a 68k `ModalDialog` or `Alert` filter, a `TrackControl`
     action procedure, a control's stored action procedure and a
     dialog's user items are called back in 68k code, with their
     parameters, from inside the native Toolbox routine.
5. **Shared data.** Windows, ports, menus, handles and resources are
   already in guest memory in the Mac's own big-endian layout, so a
   program that reads `(**h).field` or walks a `WindowRecord` directly
   sees what it expects.
6. **Processes.** Each 68k application is a process of Ninefold's
   cooperative Process Manager. Its process runs the interpreter on its
   own native stack; when the 68k code asks for an event and there is
   none, the native Event Manager yields to the Finder, exactly as a
   native application does. When the Process Manager switches to a 68k
   process it refreshes the low memory the program sees (`CurrentA5`,
   `CurApName`, `Ticks`, `WindowList` and so on).
7. **Ending.** `ExitToShell` (or returning from `main`) ends the
   application, and the Process Manager closes its windows and resource
   file and frees its A5 world. A crash ends only the application, with
   an alert naming the cause: an illegal instruction, a bus error with
   the address, a line F instruction the coprocessor doesn't have, or a trap Ninefold doesn't
   have, by name ("…because it called Pack6 ($A9ED), which
   Ninefold doesn't have yet").

### What the program is told

| Question | Answer |
|---|---|
| `Gestalt('sysv')` | $0700: the calls of System 7.0 |
| `Gestalt('proc')`, `('cput')` | a 68040 (0.56; a 68020 before) |
| `Gestalt('fpu ')` | 3: the 68040's FPU (0.56; 2, a 68882, from 8h) |
| `Gestalt('mmu ')`, `('vm  ')` | none |
| `Gestalt('qd  ')` | $0100: 8-bit Color QuickDraw |
| `Gestalt('addr')` | 32-bit addressing |
| `Gestalt('ram ')`, `('lram')` | the size of the Mac heap's address space |
| anything else | `gestaltUndefSelectorErr` |
| `SysEnvirons` | a Mac II-class machine with a 68040 (`env68040`), an FPU and Color QuickDraw, System 7.0 |
| `CPUFlag` | 4: a 68040 |
| `ROM85` | $3FFF: a 128K ROM or later with Color QuickDraw |

The 68k code runs in supervisor state, as applications did on a real
68k Mac. The clock (`Time`, `ReadDateTime`) is Ninefold's own, set in
Date & Time and kept across restarts ([TOOLBOX.md](TOOLBOX.md#date-and-time-srckernelclockc));
the Pi 400 has no battery clock, so time spent switched off is lost.

## Files

A 68k application reaches files the way a Mac application does, and
Ninefold answers with its own code on its own volumes (the FAT32 card,
HFS and HFS Plus disks and images):

* **The File Manager** (`src/toolbox/filemgr.c`): the parameter-block
  traps (`_Open`, `_Read`, `_Write`, `_GetEOF`, `_SetFPos`, `_Create`,
  `_Delete`, `_Rename`, `_GetFileInfo`, `_GetVol`, `_HOpen`... and
  `_HFSDispatch`: `PBGetCatInfo`, `PBOpenWD`, `PBDirCreate`,
  `PBCatMove`, `PBMakeFSSpec` and others) and the FSSpec calls
  (`FSMakeFSSpec`, `FSpOpenDF`, `FSpCreate`, `FSpDelete`, `FSpRename`,
  `FSpCatMove`, `FSpExchangeFiles`...). The application's parameter
  blocks and FSSpecs are read and written in place, in the Mac's layout.
  Volumes get reference numbers -1, -2... in mount order; directories
  get HFS-style IDs (2 for a root), given out as they are first seen;
  working directories are numbered from -32000.
* **Resource files by name:** `OpenResFile`, `OpenRFPerm`,
  `HOpenResFile`, `FSpOpenResFile`, and `CreateResFile`,
  `HCreateResFile`, `FSpCreateResFile` (an empty resource fork). Files
  an application opens are closed when it ends.
* **Writing resources** (8d, `src/toolbox/resource.c`): `AddResource`,
  `ChangedResource`, `RemoveResource`, `SetResInfo`, `SetResAttrs`,
  `WriteResource`, `UpdateResFile`, `Get`/`SetResFileAttrs`,
  `UniqueID`/`Unique1ID`. Changes are made to the map in memory;
  `UpdateResFile` (and `WriteResource` and `CloseResFile`, which call it)
  writes the whole resource fork again in the standard layout, to the
  `._` file on the card. A file opened with `fsRdPerm` is read-only
  (`mapReadOnly`): its changes stay in memory, as on the Mac. As on the
  Mac, a changed resource can't be released or detached until it is
  written (`resAttrErr`), and protected ones can't be changed or removed.
* **Pictures** (8d, `src/toolbox/picture.c`): `OpenPicture`,
  `ClosePicture`, `DrawPicture`, `KillPicture`, `GetPicture`,
  `PicComment`, and picture items in dialogs and alerts. Version 1 and
  version 2 pictures are drawn; recording writes extended version 2.
  Details and limits in [TOOLBOX.md](TOOLBOX.md).
* **Standard File** (`src/toolbox/stdfile.c`): `SFGetFile`, `SFPutFile`,
  `SFPGetFile`, `SFPPutFile`, `StandardGetFile`, `StandardPutFile`, and
  `CustomGetFile`/`CustomPutFile` without their custom parts. The Open
  dialog lists a folder in the Mac's order, with a pop-up of the folders
  above it and a Desktop button for the volumes; it filters by file type
  and calls the application's 68k file filter. Arrow keys, Command-up
  and Command-down, typing a name's first letters and double-clicks work
  as on the Mac. The Save dialog has the name field and asks before
  replacing a file. Its `'DLOG'`, `'DITL'` and `'ALRT'` resources
  (IDs -6042, -6043, -3996, as the Mac's) are Ninefold's, in its ROM.
* **Documents from the Finder:** opening a document whose creator is a
  68k application on the card launches it with the document in
  `AppParmHandle`, so `CountAppFiles`/`GetAppFiles` (in the SDK) and
  `GetAppParms` find it. The application's default directory is its
  own folder. When an application ends, the Finder reads the folder its
  window shows again, so files the application saved there appear.

Writing needs a writable FAT volume (with `ninefold/allow-writes`, as
for the Finder). A file opened for writing is kept in memory and written
back when it is closed or flushed, or when the application ends (up to
16 MB a fork). Resource forks and Finder info go into the `._` file
beside the file, as macOS writes them. Names are Mac Roman, at most 31
characters: a longer name on the card is shown shortened with `#` and a
few hex digits, as Mac OS 9 showed long HFS Plus names, and characters
FAT can't store become `_` there.

**Jotter** (`apps68k/jotter/`) is the sample: one text document at a
time in a window with TextEdit and a scroll bar; New, Open, Close, Save,
Save As and Quit; Cut, Copy, Paste, Clear and Select All. Its documents
are `TEXT` files with creator `NfJt`, so the Finder opens them in
Jotter. A file with LF or CR LF line ends (from macOS, Linux or Windows)
is read as Mac text and written back with LF if that is what it had.
Like any TextEdit application it holds at most 32,000 characters.

## Building a 68k application

The SDK builds 68k applications from C with clang, whose LLVM back end
has an (experimental) M68k target. It is Ninefold's own and does not use
Retro68 or the Apple headers.

```
make            # builds build/apps68k/Hello68k and ._Hello68k if clang can target m68k
make sdimage    # puts it in Applications on the sample card
```

Check your clang with `clang --print-targets | grep m68k`. Ubuntu's
clang 18 includes the target. Apple's clang (Xcode) does not, and LLVM
builds leave experimental targets out unless
`LLVM_EXPERIMENTAL_TARGETS_TO_BUILD=M68k` is set. To use another clang, set
`M68K_CC=/path/to/clang`. Without a suitable clang, the 68k
applications are skipped and everything else still builds.

An application is a C file and a resources script:

```make
$(eval $(call m68k_app,Hello68k,apps68k/hello/hello.c,apps68k/hello/resources.py))
```

* `sdk68k/Mac.h` has the Mac types (with 68k alignment), constants, and
  `Traps.h`, the Toolbox calls generated from the trap table. Strings
  in `"\p..."` are Pascal strings.
* `crt0.c` relocates the code, then calls `main` and `ExitToShell`.
  `libc68k.c` has `qd`, `memset`, `memcpy`, `strlen` and a few helpers.
* `tools/link68k.py` links the objects into one `'CODE'` 1 segment
  (with a jump table of one entry in `'CODE'` 0), adds the resources,
  and writes the data fork and the `._` AppleDouble file with the
  `APPL` type and creator.

Workarounds for the young LLVM back end:

* At `-O2` without `-fpic`, clang 18 emits PC-relative stores to
  globals, which the 68k doesn't have. `tools/m68kfix.py` makes every
  writable internal global external in the IR, and the code is built
  with `-fpic`, so globals go through a table; `crt0` fixes up the
  table's absolute addresses at start.
* It spills 16-bit values to 2-byte stack slots with 4-byte `movem.l`,
  overwriting half of the next slot, and it sign-extends address
  registers with `ext.l %aN`, which the 68k doesn't have (its object
  writer silently encodes `ext.l %dN` instead). So C goes to assembly,
  `tools/m68kspill.py` turns those into `movem.w` and `movea.w`, and the
  assembly is assembled. (Jotter found the first: a pointer kept across
  calls came back as $FFFFxxxx. Hello 68k had been running the second
  wrongly without it showing.)
* Its assembler doesn't accept every 68k mnemonic, so the trap glue in
  `glue.s` is written out as instruction words.
* Procedures the Toolbox calls back (filters, action procedures) use the
  Pascal convention, which clang can't produce, so SDK programs pass
  `nil` for them; the dispatcher does call 68k procedures written in
  assembly or by other compilers.

The output is meant to be an ordinary 68k application, but it has only
been run on Ninefold, not on a real Mac or another emulator.

## Applications built with Retro68

[Retro68](https://github.com/autc04/Retro68) is a GCC-based toolchain for
68k and PowerPC Macs, with a C library and C++. It is a much more complete
compiler than the SDK above. Its applications are ordinary 68k
applications: several `'CODE'` segments, a `'RELA'` relocation resource
for each, which the program applies itself at start, and patches of
`ExitToShell` and the Segment Loader traps so that it can tidy up when it
quits. Ninefold runs them unchanged.

To build Retro68, follow its README. Ninefold uses only the open
**Multiversal Interfaces**, so build it without Apple's Universal
Interfaces. It needs CMake, Boost and the GMP, MPFR and MPC libraries, and
takes a while. Then point Ninefold's build at its `toolchain` folder:

```
make RETRO68=/path/to/Retro68-build/toolchain            # builds build/apps68k/Almanac, Swatches, Interest, Plotter, Gazette, Courier, Telegraph and their ._ files
make RETRO68=/path/to/Retro68-build/toolchain sdimage    # puts them on the sample card
make RETRO68=/path/to/Retro68-build/toolchain test       # also runs Almanac, Interest, Plotter, Gazette, Courier and Telegraph in the host test
```

`apps68k/retro68/retro68.mk` builds each application with Retro68's CMake
support (`add_application`). It then copies the AppleDouble file Retro68
writes (`%Almanac.ad`, holding the Finder info and the resource fork) to
`._Almanac` beside an empty data fork, which is how Ninefold keeps a Mac
file on a FAT card. You can copy any Retro68 application to a card the
same way: an empty file named after the application in `Applications`,
and its `%Name.ad` renamed to `._Name` beside it.

Almanac, Courier and Telegraph also build as PowerPC applications with a
Retro68 configured for PowerPC (`RETRO68PPC=...`, milestone 9c). A
PowerPC application's code is its data fork (`Name.pef`), so on the card
it is that file, not an empty one, beside its `._Name`. The host test
runs them through the same checks, and their Toolbox calls reach this
dispatcher through the same 68k glue; see
[PPC.md](PPC.md#running-powerpc-applications-milestone-9c).

Almanac (`apps68k/retro68/almanac/almanac.c`) lists the months of the
current year, with each month's length and the weekday it starts on
(worked out with `DateToSeconds` and `SecondsToDate`). Click, Shift-click
or drag to select months; the line below counts them, and a double-click
"opens" one.

Swatches (`apps68k/retro68/swatches/`) shows a colour at a brightness.
Its Colour menu is drawn by its own menu definition, a grid of eight
swatches, and its brightness slider by its own control definition: drag
the knob (the Control Manager drags a gray outline, as on a Mac), or
click either side of it to move ten steps. Both definitions are compiled
into the application; a 10-byte `'MDEF'` and `'CDEF'` resource holds 68k
code that jumps to them (`move.l L1(pc),-(sp)`, `rts`, then the address,
which the application fills in at start), the usual way to keep a
definition in an application's own code.

Interest (`apps68k/retro68/interest/`) works out a loan: type an amount,
a yearly rate and a number of years, then click *Calculate* or press
Return, and it shows the monthly payment, the total paid, the interest,
and what the amount would grow to if saved at that rate instead. All of
it is SANE's 80-bit arithmetic: the fields' text goes to decimal records
(`PStr2Dec`), to extended (`_FP68K`), through the annuity and compound
functions (`_Elems68K`) and back to text (`Dec2Str`). The Multiversal
Interfaces don't declare SANE, so Interest declares the few package
calls it makes in `saneglue.h`, with Retro68's inline trap words.

Plotter (`apps68k/retro68/plotter/`) is compiled with `-m68020 -m68881`,
so its floating point is coprocessor instructions (`FMUL`, `FADD`,
`FCMP`, `FBcc`, `FINTRZ`, `FMOVEM` and so on, as GCC emits them, and
`FSQRT`, `FSIN`, `FCOS`, `FETOX` and `FMOVECR` through a line of inline
assembly each). It shows a square root, π from the constant ROM,
sin 1 + cos 1 and e to twelve places, and plots a Mandelbrot set
(96 × 64 points, 64 iterations, in 80-bit arithmetic) with the number of
points inside it. It uses no library maths: Retro68's libraries are
built for soft floating point, whose calling convention for results
differs from `-m68881` code's.

Gazette (`apps68k/retro68/gazette/`) lists what the calls of milestone 8i
answer, one per line: a long date and a short date and time
(`IUDateString`, `IUTimeString`, `IsMetric`, `GetIntlResource`), six words
sorted with `IUMagString`, its own process (`GetCurrentProcess`,
`GetProcessInformation`, `GetNextProcess`, `SameProcess`), a round trip
through the clipboard (`ZeroScrap`, `PutScrap`, `GetScrap`), `PackBits`,
`UnpackBits` and `StuffHex`, a date read from text with its weekday
(`StringToDate`, `LongDateToSeconds`, `LongSecondsToDate`),
`KeyTranslate`, `TruncString`, `Microseconds`, temporary memory, and the
Print Manager (`PrOpen`, `PrError`, `PrintDefault`) and
`GetStdFilterProc`. The host test checks every line; in QEMU it finds two
processes, the Finder and itself.

Courier (`apps68k/retro68/courier/`, creator `NfCo`) takes Apple events
(`isHighLevelEventAware` in its `'SIZE'`). It installs handlers for the
four required events and two of its own, and lists what happens: what
`Gestalt` says about Apple events, the Open Application it is sent (with
the handler's reference constant, 7), `AEGetEventHandler` finding a
handler again and not finding one it never installed, a "ping" with the
number 41 that it sends itself with `kAEWaitReply` and whose reply holds
42 and the word "pong", and an event with no handler, whose reply carries
`errAEEventNotHandled` (−1708). Its handlers check that they read every
required parameter (`keyMissedKeywordAttr`), as Inside Macintosh asks.
A document opened while it runs is listed by name from the `FSSpec` in
the Open Documents event. *File > Quit* sends Courier a Quit Application event
with `kAENoReply`, and its quit handler ends the event loop. The sample
card's Mac Samples folder, in Mac Documents, has a letter for it. Since 8k it also takes
notes from other applications (`'NfCo'`/`'note'`) and shows each with the
name of the process that sent it, from the event's address attribute.

Telegraph (`apps68k/retro68/telegraph/`, creator `NfTg`) sends Apple
events to Courier and to the Finder, addressed by signature
(`typeApplSignature`). Its buttons send Courier a ping and wait for the
answer (42 and "pong"), send Courier a note with no reply wanted, send
the Finder Open Documents for the letter on the sample card (the Finder
opens it in Courier, and starts Courier if it isn't running), and send
Courier Quit Application. Its first line says whether Courier is
running, from the Process Manager's list (`GetNextProcess`,
`GetProcessInformation`). An event sent to Courier when it isn't running
gets `procNotFound` (−600).

All of Retro68's 68k samples were run on the host. Hello World (C and
C++), Dialog (with a 68k user item framing the default button), Raytracer
and Raytracer2 (soft floating point, about 800 million instructions for
the C++ one) and the Launcher's console all work. Since 8f, WDEFShell's two custom
windows are drawn by its `'WDEF'` (one reached through a 10-byte stub,
one a separate code resource), and can be dragged by their title tab.
MPWTool (an MPW tool, not an
application) and the system extension sample were not tried.

## More of the Toolbox (milestone 8i)

8i fills in calls that ordinary applications make early, often before
they open a window, so that they don't stop at the first one Ninefold
lacked. All of it is Ninefold's own code, written from the descriptions
in Inside Macintosh (volumes I and II, *Text*, *Processes*, *Memory*,
*More Macintosh Toolbox*); the selectors were checked against the open
Multiversal Interfaces. `src/mac68k/moretraps.inc` has the dispatchers.

* **Scrap Manager** (`src/toolbox/scrap.c`): `ZeroScrap`, `PutScrap`,
  `GetScrap`, `InfoScrap`, `LoadScrap`, `UnloadScrap`, with `ScrapStuff`
  at its low-memory address ($960). The desk scrap is one handle in the
  system zone, shared by every application, so a 68k program's Copy can
  be pasted in another. TextEdit's scrap is the low-memory `TEScrpHandle`
  and `TEScrpLength`, and `TECopy` and `TECut` also put the text on the
  desk scrap; `TEFromScrap` and `TEToScrap` move it between the two.
* **International Utilities** (`Pack6`, `src/toolbox/intl.c`):
  `IUDateString`, `IUTimeString`, their `P` forms with an `'itl0'`/`'itl1'`
  handle, `IUGetIntl`/`GetIntlResource`, `IUSetIntl`, `IUMetric`,
  `IUMagString`, `IUMagIDString` and their `P` forms, `IUClearCache`.
  The tables are Ninefold's own, for the United States (12-hour time, M/D/Y
  short dates, "Tuesday, December 8, 2026"), built in the documented
  `Intl0Rec`/`Intl1Rec` layouts unless the application's resource file has
  `'itl0'` or `'itl1'` resources, which are then used. Sorting compares
  letters by their base letter, ignoring case and diacritical marks, with
  ligatures as their letters; ties go to upper case, then unmarked
  letters, then the character codes. This is close to the Roman `'itl2'`
  order but not checked against it.
* **Script Manager** (`_ScriptUtil`): one script, Roman. `FontScript`,
  `IntlScript`, `FontToScript`, `KeyScript`, `GetScriptManagerVariable`,
  `GetScriptVariable` (the set calls are accepted and change nothing),
  `CharByte`, `CharType`, `Pixel2Char`, `Char2Pixel`, `Transliterate`
  (case only), `FindWord` (letters, digits and underscores make words),
  `HiliteText`, `DrawJust` and `MeasureJust` (no justification: the slop
  is ignored), `VisibleLength`, `TruncString` and `TruncText` (an ellipsis
  at the end or in the middle), `LongSecondsToDate` and
  `LongDateToSeconds` (64-bit seconds, the proleptic Gregorian calendar),
  `StringToDate` (month/day/year) and `StringToTime` ("1:05 PM",
  "13:05:30"), `InitDateCache`.
* **Process Manager** (`_OSDispatch`): `GetCurrentProcess`,
  `GetFrontProcess`, `GetNextProcess`, `GetProcessInformation` (name, type `'APPL'`, or
  `'FNDR'` and `'MACS'` for the Finder, the signature from the
  application file's Finder info, its `FSSpec`, its heap), `SetFrontProcess`,
  `WakeUpProcess` (nothing to wake) and `SameProcess`. A process serial
  number is {0, $100 + the process's slot}; `kCurrentProcess` works.
* **Temporary memory**: `TempNewHandle`, `TempHLock`, `TempHUnlock`,
  `TempDisposeHandle`, `TempFreeMem`, `TempMaxMem`, `TempTopMem`. There
  is no MultiFinder temporary heap: the handles come from the
  application's own heap.
* **Print Manager** (`_PrGlue`): since 0.52 it prints, to PDF files;
  see [Colour QuickDraw devices and printing](#colour-quickdraw-devices-and-printing-052).
* **Dialogs**: `_DialogDispatch`'s `SetDialogDefaultItem`,
  `SetDialogCancelItem`, `SetDialogTracksCursor` and `GetStdFilterProc`,
  whose filter (6 bytes of 68k code in low memory) returns FALSE, so that
  `ModalDialog`'s own handling of Return, Enter, Escape and Command-period
  takes over; `CouldDialog`, `FreeDialog`, `CouldAlert`, `FreeAlert`
  (nothing to preload) and `ErrorSound` (alerts beep with `SysBeep`).
* **Menus and controls**: `PopUpMenuSelect` (the menu opens with the
  chosen item at the given point, and is tracked until the button comes
  up), `InsertResMenu`, `DragControl` (a gray outline, then `MoveControl`),
  `GetCVariant`, `GetWVariant`.
* **Utilities**: `PackBits` and `UnpackBits` (the documented run-length
  format), `StuffHex`, `KeyTranslate` (the US keyboard layout of the
  published virtual key codes, with Shift, Caps Lock and Control; no
  Option characters and no dead keys; the `'KCHR'` passed is not read),
  and `_Microseconds` (A0:D0, from the system timer).

## Apple events (milestones 8j and 8k)

8j adds the Apple Event Manager, written from *Inside Macintosh:
Interapplication Communication*; the `_Pack8` selectors and the constants
were checked against the open Multiversal Interfaces. The data model is in
`src/toolbox/aem.c`, and the dispatcher and the delivery of events are in
`src/mac68k/aevents.inc`. All of it is Ninefold's own code.

* **Descriptors, lists and records**: `AECreateDesc`, `AEDisposeDesc`,
  `AEDuplicateDesc`, `AECoerceDesc`, `AECoercePtr`, `AECreateList`,
  `AECountItems`, `AEPutPtr`, `AEPutDesc`, `AEGetNthPtr`, `AEGetNthDesc`,
  `AESizeOfNthItem`, `AEDeleteItem`, and the keyword calls for parameters
  and attributes (`AEPut`/`AEGet`/`AESizeOf`/`AEDelete` `Param`, `Attribute`,
  `Ptr` and `Desc`). A list, record or Apple event is a handle in
  Ninefold's own private format (Apple's is private too and not copied);
  applications only ever see it through these calls.
  Coercion is built in: among the integers (`'shor'`, `'long'`, `'magn'`)
  and booleans (`'bool'`, `'true'`, `'fals'`), among the four-character
  types (`'type'`, `'enum'`, `'keyw'`), to the same type or `typeWildCard`,
  and from a single descriptor to a one-item list.
* **Events**: `AECreateAppleEvent` (with the event class, ID, target,
  return ID and transaction ID attributes), `AESend`, `AEProcessAppleEvent`,
  `AEInstallEventHandler`, `AERemoveEventHandler`, `AEGetEventHandler`
  (an exact class and ID first, then `typeWildCard` for the ID, the class,
  and both), `AEGetTheCurrentEvent`, `AESetTheCurrentEvent`,
  `AESuspendTheCurrentEvent`, `AEResumeTheCurrentEvent`,
  `AEInteractWithUser` (it brings the application forward),
  `AEGetInteractionAllowed`, `AESetInteractionAllowed` and `AEResetTimer`.
  `keyMissedKeywordAttr` is worked out from the parameters a handler has
  not read, so the usual check for required parameters works.
* **Delivery**: an application whose `'SIZE'` resource sets
  `isHighLevelEventAware` gets Apple events as `kHighLevelEvent` (23)
  event records from `WaitNextEvent`, `GetNextEvent` and `EventAvail`
  (the `highLevelEventMask` bit), with the event class in `message` and the ID
  in `where`. It is queued Open Application when it starts, or Open
  Documents (a list of `FSSpec`s) when the Finder opens it with a
  document. When a document is opened in the Finder while its application
  already runs, an aware application is brought forward and sent Open
  Documents. An application that isn't aware gets the document through
  `AppParmHandle` when it starts, as before, and is only brought forward
  when it already runs. `Gestalt('evnt')` answers 1.
* **Sending to itself** (8j): to a `typeProcessSerialNumber` address of
  `kCurrentProcess`, its own serial number or (8k) its own signature.
  With `kAEWaitReply` the handler runs at once and the reply is an Answer
  event (`'aevt'`/`'ansr'`), with `keyErrorNumber` when the handler
  failed. With `kAENoReply` or `kAEQueueReply` a copy of the event is
  queued, to come back through the event loop.
* **Sending to others** (8k): to another application that takes Apple
  events, or to the Finder, addressed by process serial number or by
  signature (`typeApplSignature`: an application file's creator, or
  `'MACS'` for the Finder). A copy of the event is queued for it. The copy's
  `keyEventSourceAttr` is `kAELocalProcess`, and its `keyAddressAttr` is the
  sender's process serial number, so a handler can tell who sent it. When
  the receiver's handler returns, the Answer event goes back. With
  `kAEWaitReply`, `AESend` waits for it while the other applications run (the
  Process Manager switches away), and returns it as the reply. The wait lasts
  up to the timeout: `kAEDefaultTimeout` is about a minute (3600 ticks),
  `kNoTimeOut` waits for ever, and anything else is a number of ticks. After
  the timeout `AESend` returns `errAETimeout` (−1712), or `connectionInvalid`
  (−609) if the receiver ended first. With `kAEQueueReply` the answer comes
  later as an event, for the application's `'ansr'` handler. An application
  that isn't running gets `procNotFound` (−600), and one that doesn't take
  Apple events (a native application, or a 68k one without
  `isHighLevelEventAware`) gets `connectionInvalid`. A suspended event's
  reply goes back when it is resumed.
* **The Finder** (8k) takes Open Documents: it opens each item as a
  double-click would (a folder in its window, an application, a document in
  its application, a text file or picture in its viewer) and answers
  `fnfErr` for an item that isn't there. It accepts Open Application and
  answers `errAEEventNotHandled` to everything else.
* **Restart and Shut Down** (8k) send each application Quit Application
  (`kAEQueueReply`) and wait up to 20 seconds while they quit. If an
  application answers with an error (it was cancelled, for instance) or
  hasn't quit by then, the Finder cancels and says so. If an application
  can't be asked (a native one, or a 68k one that doesn't take Apple
  events), nothing is sent and the Finder says to quit it first. On a Mac
  the Process Manager quit such applications by choosing Quit from their
  File menu for them; Ninefold doesn't.
* **Not there**: the Apple Event Object Model (`AEResolve` answers
  `errAENoSuchObject`; accessors and object callbacks are accepted and not
  called), coercion and special handlers (accepted and kept nowhere), and
  `AESend`'s idle and filter procedures: they are not called, so an
  application's windows aren't updated while it waits for a reply. There is
  no `AEInteractWithUser` negotiation between applications (the
  application asking is brought forward), and no Apple events to other
  computers (`typeTargetID`) or to native applications. Two applications
  waiting for each other's replies both wait until the timeout.

## Sound and more traps (milestones 11 and 12)

68k programs get the Sound Manager: `SndNewChannel`, `SndDisposeChannel`,
`SndDoCommand`, `SndDoImmediate`, `SndPlay`, `SndControl` and
`_SoundDispatch` (`$A800`). Its selector in D0 has the number of
parameter words in the high byte, the routine in the next byte, and the
part in the low word. The values are the Multiversal Interfaces' values.
Callbacks run as 68k code. Gestalt `'snd '` reports sound output and
stereo. Sound input and MACE are not there. See [SOUND.md](SOUND.md) and
`src/mac68k/soundtraps.inc`.

Milestone 12 adds the traps listed in
[APPEARANCE.md](APPEARANCE.md#compatibility-milestone-12)
(`src/mac68k/compattraps.inc`). The host test runs two hand-assembled
programs, `sound.rsrc` and `compat.rsrc`. They check the results and
that each trap leaves the stack balanced.

## Colour QuickDraw devices and printing (0.52)

Ninefold's screen is one 32-bit device. Since 0.52 applications can ask
about it the way Colour QuickDraw applications do, draw offscreen in
graphics worlds, use palettes, and print. All of it is Ninefold's own
code, written from *Inside Macintosh: Imaging With QuickDraw* and
*Advanced Color Imaging*; the selectors are those of the Multiversal
Interfaces. The traps are in `src/mac68k/cqd.inc` and
`src/mac68k/printing.inc`; 68k and PowerPC applications get the same
ones (InterfaceLib exports them).

* **Graphics devices.** `GetMainDevice`, `GetDeviceList`, `GetGDevice`,
  `SetGDevice`, `GetNextDevice` (there is no second screen),
  `GetMaxDevice`, `TestDeviceAttribute`, `SetDeviceAttribute` and
  `DeviceLoop`. The main `GDevice` record is made the first time it is
  asked for, in the system heap: a direct device (`gdType` 2) whose
  `gdPMap` is the screen's own `PixMap`, with `gdRect` the screen and
  the flags of a main, active screen. `MainDevice`, `DeviceList` and
  `TheGDevice` in low memory point to it. `DeviceLoop` calls the
  drawing procedure once, for that device, at depth 32.
* **Ports and pixel maps.** `OpenCPort`, `InitCPort`, `CloseCPort`,
  `NewPixMap`, `DisposePixMap`, `CopyPixMap` and `SetPortPix`.
* **Offscreen graphics worlds** (`_QDExtensions`, `$AB1D`): `NewGWorld`
  (1 or 32 bits; a depth of 0 gives 32), `UpdateGWorld`, `DisposeGWorld`,
  `GetGWorld`, `SetGWorld`, `GetGWorldDevice`, `GetGWorldPixMap`,
  `LockPixels` (always TRUE: Ninefold never purges pixels),
  `UnlockPixels`, `GetPixelsState`, `SetPixelsState`, `GetPixBaseAddr`,
  `PixMap32Bit`, `QDDone`, `OffscreenVersion` and the `...Changed`
  calls, which have nothing to do.
* **Colour Manager.** `Color2Index` and `Index2Color` (on a direct
  device the index is the colour itself, $00RRGGBB), `InvertColor`,
  `RealColor` (every colour is exact), `GetCTSeed`, `QDError`,
  `GetCTable` (an application's `'clut'`, else the standard tables 1, 2,
  4 and 8 and the grays 33 to 40, made the way the system's are:
  the 8-bit table is the 6 × 6 × 6 cube, then ramps), `DisposeCTable`,
  `OpColor` and `HiliteColor`.
* **Palette Manager.** `InitPalettes`, `NewPalette`, `GetNewPalette`
  (`'pltt'`), `DisposePalette`, `ActivatePalette`, `SetPalette`,
  `NSetPalette`, `GetPalette`, `PmForeColor`, `PmBackColor`,
  `GetEntryColor`, `SetEntryColor`, `GetEntryUsage` and `SetEntryUsage`;
  `_PaletteDispatch`'s `HasDepth` (TRUE for 32 bits only), `SetDepth`
  (`cDepthErr` for any other depth: the screen's depth is fixed) and
  `PMgrVersion`. A window's palette only chooses the colours
  `PmForeColor` and `PmBackColor` draw with; with 32 bits on the screen
  there is nothing to animate or reserve.

### Printing

The Print Manager prints to a PDF file. A document printed by a program
becomes `Printouts/<the front window's title>.pdf` on the card (with
" 2", " 3" and so on when that name is taken), file type `'PDF '`. A
program prints the way it always has:

1. `PrOpen`, then `PrintDefault` or `PrValidate` on its `TPrint` record.
   Ninefold's driver fills it as a 72 dpi printer would: US Letter (or
   A4), portrait (or landscape), a page with half-inch margins, one
   band, and a draft job (`bJDocLoop` = `bDraftLoop`, so there is no
   spool file and `PrPicFile` has nothing to do).
2. `PrStlDialog` (Page Setup: paper and orientation) and `PrJobDialog`
   or `PrDlgMain` (Print: all pages, or a range). They are the ROM's
   dialogs -8192 and -8191. The choices are kept in the record's
   `printX` words, which belong to the driver. The init routines of
   `PrStlInit`, `PrJobInit` and `PrDlgMain` are not called: there are no
   custom items.
3. `PrOpenDoc` gives the printing port, a colour port as big as the page
   (allocated if the program passes NULL). `PrOpenPage` makes it the
   current port, sets it as for a new page and starts recording a
   QuickDraw picture; the program draws; `PrClosePage` ends the
   recording and turns the picture into a PDF page
   (`src/toolbox/print.c`, see [TOOLBOX.md](TOOLBOX.md#printing-to-pdf)).
   Pages outside the range chosen in the Print dialog are dropped.
4. `PrCloseDoc` writes the file; `PrError` (low memory `PrintErr`,
   $944) says how it went. `PrGeneral` answers `getRslDataOp` (one
   resolution, 72 dpi), `setRslOp` (72 dpi only), the draft-bits
   operations and `getRotnOp`.

Shapes, lines, text and patterns become PDF vector graphics, and text
is set in the PDF's standard fonts (Times, Helvetica, Courier, Symbol)
at the size the program asked for, as a PostScript printer would set
it; pixel images (`CopyBits`, including from a 32-bit graphics world)
become images. Poster, an original Retro68 sample for the 68k and the
PowerPC, draws a poster with RGB colours and an offscreen tile and
prints it with a second page of notes; the host test prints it twice
and reads the PDFs back.

## MacTCP (0.55)

MacTCP was the Mac's TCP/IP before Open Transport, and 68k applications
kept using it long after: Open Transport shipped a MacTCP-compatible
driver so they would still work. An application opens the driver
`.IPP` with `PBOpen` and makes its requests with `PBControl` on TCP
parameter blocks, synchronously or asynchronously, with a completion
routine and an asynchronous notification routine (ASR) per stream.

Ninefold's driver (`src/mac68k/mactcp.inc`) is **not** Apple's MacTCP
and contains no Apple code. It is the driver's interface, written from the
Multiversal Interfaces' MacTCP definitions (clean-room, checked against
Universal Interfaces 3.4.2): the parameter blocks, the `csCode`s, the
error numbers, the ASR events and the connection states. Ninefold's own
TCP/IP stack ([NETWORK.md](NETWORK.md)) answers the requests. There is
no `.IPP` resource and no driver code in the guest: `_Open` with that
name, and `_Control` and `_Close` on its reference number (-65), are
taken by the trap dispatcher before the File Manager sees them.

| `csCode` | Call | State |
|---|---|---|
| 15 | `ipctlGetAddr` | the address and mask (0 without a network) |
| 30 | `TCPCreate` | a stream on the application's receive buffer (at least 4096 bytes), its ASR and user data |
| 31, 32 | `TCPPassiveOpen`, `TCPActiveOpen` | listening (a given or a chosen port) and calling; the remote and local addresses and ports are filled in |
| 34 | `TCPSend` | from a write data structure (a gather list), however long; the list is not changed |
| 35, 36 | `TCPNoCopyRcv`, `TCPRcvBfrReturn` | the data are lent from the stream's own receive buffer, one entry per call, until given back |
| 37 | `TCPRcv` | into the application's buffer; `commandTimeoutValue` is kept |
| 38, 39 | `TCPClose`, `TCPAbort` | closing the sending side; ending at once |
| 40 | `TCPStatus` | the connection state, addresses, ports and unread data |
| 42 | `TCPRelease` | the stream ends, waiting calls complete with `connectionTerminated` |
| 20 | `UDPCreate` (0.64) | a UDP stream on the application's receive buffer, its notification routine and user data; port 0 takes a free one, which is written back; a port already in use is `duplicateSocket` |
| 21, 22 | `UDPRead`, `UDPBfrReturn` (0.64) | the next datagram is lent from the stream's buffer, with who sent it, until given back; `timeOut` is in seconds, 0 waits for ever |
| 23 | `UDPWrite` (0.64) | one datagram from a write data structure, up to 1472 bytes (larger is `invalidLength`) |
| 24 | `UDPRelease` (0.64) | the stream ends; its buffer is given back and waiting reads complete with `connectionTerminated` |
| 25–29, 41, 43 | `UDPMaxMTUSize`, `UDPStatus`, the multiport calls, `TCPExtendedStat`, `TCPGlobalInfo` | `controlErr` (-17) |

An asynchronous call returns at once with `ioResult` 1. Ninefold
finishes it between the application's slices of 68k code (at most a
millisecond apart), sets `ioResult` and calls `ioCompletion` with A0 the
parameter block and D0 the result. The ASR is called as a Pascal
routine with the stream, the event, the user data, a `terminReason` and
an ICMP report pointer. It gets `TCPDataArrival` when data come with no
receive waiting, `TCPClosing` when the other side closes, and
`TCPTerminate` when the connection ends. Each event is sent once, and
before the call that reports the same thing completes. The streams close when the application quits.
A UDP stream's notification routine (a Pascal routine with the stream,
the event, the user data and an ICMP report pointer) gets
`UDPDataArrival` once for each datagram that arrives while no read is
waiting. Since 0.64 the driver also has its turn whenever the
application calls `SystemTask`, so an application that waits for its
ASR in a `SystemTask` loop hears it.

**UDP (0.64).** The Multiversal Interfaces number MacTCP's UDP calls
but leave its parameter blocks out, so `sdk68k/include/MacTCP.h` declares
them (`UDPiopb` and its `create`, `send`, `receive` and `mtu` blocks),
with Apple's names, under Apple's guard. The fields, in order, with
their sizes and the 68k's two-byte alignment, were checked against the
`MacTCP.h` of Apple's Universal Interfaces; no text of it is used, and
the header asserts every offset. Where the published descriptions leave
something open, these are Ninefold's own choices: datagrams are lent one
at a time, in the order they came, until `UDPBfrReturn`; a datagram
longer than the whole buffer is cut to fit; there is no minimum buffer
size; and the stream's buffer only has to be given (a null buffer or a
zero length is `invalidBufPtr`).

**Not there:** the resolver's `AddrToName`, `EnumCache`, `HInfo`
and `MXInfo` (below); `TCPGlobalInfo` and `TCPExtendedStat`, whose result blocks the
definitions don't give; UDP's MTU, status and multiport calls; urgent data and push flags (`markFlag` and
`urgentFlag` are always 0); ICMP reports; and `terminReason`, which is always 0
because its codes are not in the definitions. Completion routines and
ASRs run between slices, not at interrupt time, which an application
can't tell apart unless it waits in a loop for its own completion
routine without calling the Toolbox. It is for 68k applications; PowerPC
ones should use Open Transport ([PPC.md](PPC.md#open-transport-054)).
Since 0.56 Relay is also built for the PowerPC and runs in the
host test: its calls go through InterfaceLib's `PBControlSync` and
`PBControlAsync`, and its completion routine is a register-based
routine descriptor ([PPC.md](PPC.md#mixed-mode-callbacks-into-powerpc-code)).
Like Open Transport, it has
not yet been tried on a real network: QEMU's Pi has no network card,
and the host test uses a made-up one.

### The name resolver (0.65)

Programs that used MacTCP looked names up with a few lines of glue
Apple gave developers (`dnr.c`): `OpenResolver` loads code from a
`'dnrp'` resource, looking in MacTCP's control panel and then down
the resource chain, and calls it as a C function. Each call passes a
selector, then that call's arguments, and gets an `OSErr` back.
`StrToAddr`, `AddrToStr`, `CloseResolver` and the rest pass on their
arguments with their selector. The code and the glue are Apple's;
Ninefold ships neither.

Ninefold's System resources have a `'dnrp'` of their own: 36 bytes of
68k code, written for Ninefold (`tools/mksystem.py`, which gives the
instructions). It hands its caller's stack to the `.IPP` driver in a
`_Control` with a `csCode` of Ninefold's own (`$4E44`), and returns
the driver's answer in D0. The driver (`src/mac68k/mactcp.inc`)
answers with Ninefold's own DNS resolver:

| Selector | Call | Ninefold |
|---|---|---|
| 1 | `OpenResolver` | `noErr`; there is no hosts file to read |
| 2 | `CloseResolver` | `noErr`; answers still to come are not given |
| 3 | `StrToAddr` | an address written as a name, or a name already known, is answered at once with `noErr` (or why not) and no call of the result routine. Otherwise it returns `cacheFault`, sets `rtnCode` to `cacheFault`, and later fills in the `hostInfo` (the name, `addr[0]`) and calls the result routine with it and the user data |
| 4 | `AddrToStr` | the address in dotted form, ended by a NUL |
| 5–8 | `EnumCache`, `AddrToName`, `HInfo`, `MXInfo` | `dnrErr` (-23047): Ninefold's resolver asks only for addresses |

Results when a name can't be looked up: `authNameErr` when there is
no such name, `noAnsErr` when the server didn't answer, `noNameServer`
with no network, `nameSyntaxErr` for an empty name or one of 64
characters or more, and `noResultProc` when an answer would come later
but there is no result routine. A trailing dot is dropped.

Several of these are Ninefold's choices where the descriptions it
works from leave things open:
- what happens to answers still to come at `CloseResolver`;
- `rtnCode` reading `cacheFault` while a lookup is under way;
- answering an address written as a name at once.

The result routine runs between slices of the program's code and
when it calls `SystemTask`, never as a call to the resolver returns,
so `StrToAddr` has always returned first. The selectors and the
layout of `hostInfo` (276 bytes, the address at offset 260) were
checked against the interfaces `dnr.c` is used with.
`sdk68k/include/AddressXlation.h` (original) declares them for
programs built with Retro68.

PowerPC programs call the same 68k code through `CallUniversalProc`
with a C-convention procInfo. Since 0.65 Ninefold runs such calls, as
C calls a function: the arguments are pushed last to first and the
result is D0.

Since 0.64 Geomys, an open-source Gopher browser for the 68k, builds
against Ninefold's headers and browses in the host test: it asks its
DNS server over UDP, connects with TCP and shows the menu
([COMPAT.md](COMPAT.md#064)).

**Relay** (`apps68k/retro68/relay`, creator `NfRl`) is an original
Retro68 sample, for the 68k and (since 0.56) the PowerPC. Its
asynchronous calls have a completion routine that MacTCP calls with the
parameter block in A0, through a few instructions of assembly language
on the 68k. It opens `.IPP` and asks for the address. It then
fetches a page from a web server three ways: synchronously with
`TCPRcv`, asynchronously with `PBControlAsync` and `TCPNoCopyRcv` driven
from its event loop, counting its ASR's events, and as a server
listening on port 7007 that echoes each caller. Then it makes three
mistakes on purpose (a refused port, a UDP stream with no buffer, a
stream that isn't one). Last (since 0.64) it looks up a name over UDP:
it asks the router (the address's last byte 1) on port 53 for
`relay.ninefold` with a DNS question it builds itself, waits in a
`SystemTask` loop for its notification routine, reads the answer with
`UDPRead` and gives the buffer back. Since 0.65 it also loads the
resolver's code itself, as `dnr.c` does, and calls it. It looks up a
name that takes a moment, through the result routine, and an address
and a name that doesn't exist, both answered at once. Then it calls
`AddrToStr` and `CloseResolver`, on the 68k and the PowerPC. The address
in its window is `10.0.0.80:80`, which the host test's made-up network
serves; change it and press Connect on a real network.

![Relay under QEMU, which has no network card: every connection fails with openFailed](media/ninefold-055-relay-qemu.png)

## Desk accessories (0.57)

Desk accessories, the small programs in the Indigo menu, are drivers: a
`'DRVR'` resource holds a header and then code. The header gives:
* the driver's flags;
* how often it wants time;
* the events it takes;
* the offsets of its Open, Prime, Control, Status and Close routines;
* its name.

Ninefold's Desk Manager is original code, written from Inside Macintosh
Volume I ("The Desk Manager", "The Device Manager") and Inside Macintosh:
Devices (`src/mac68k/deskmgr.inc`). No Apple desk accessory is included
or needed.

**Where they come from.** An application's own `'DRVR'` resources (its
resource chain), and *desk accessory files*: files of type `'dfil'`, as
Font/DA Mover and System 7 made them, in the card's
`ninefold/Indigo Menu Items` folder. `AppendResMenu(m, 'DRVR')` (and
`InsertResMenu`) lists both, by name, so the Indigo menu of any
application that builds it the usual way shows them. `OpenDeskAcc` opens
one by its name. If it is open already, its window comes to the front.

**How one runs.** It runs inside the application that opened it, as it
did under System 6 without MultiFinder. Its code is 68k code in that
application's heap, and its window is in that application's window list.
The window's `windowKind` is the driver's reference number, which is
negative (units 12 on). The accessory closes when the application quits.
System 7's own way, a layer of its own for each accessory (the DA
Handler), is not done.

**What it is called with.** The Device Manager's register-based routines
are called with the parameter block in A0 and the device control entry
(DCE) in A1, and the result is taken from D0. The DCE is in a handle,
with the `'DRVR'` handle as `dCtlDriver` (`dRAMBased`). Its flags, delay,
event mask and menu come from the header. While an accessory runs, the
current resource file is the accessory's own file, which stays open as
long as the accessory does.
* **Open** when it is chosen; **Close** from `CloseDeskAcc`, from its close
  box, or when the application quits with it open.
* **Control** `accEvent`:
  * update and activate events for its window;
  * key events while its window is in front, except Command-keys, which
    go to the application's menus;
  * clicks passed on by `SystemClick`.

  An event an accessory takes is not given to the application.
  `GetNextEvent` and `WaitNextEvent` return a null event in its place.
* **Control** `accRun` every `dCtlDelay` ticks, for an accessory that set
  `dNeedTime`, from `SystemTask` and from each `GetNextEvent` and
  `WaitNextEvent`.
* **Control** `accUndo`, `accCut`, `accCopy`, `accPaste` and `accClear`
  from `SystemEdit`, which returns true when the front window is an
  accessory's.

Control is called as a queued call, so the driver returns through
`JIODone`, which points at an `RTS`. `FindWindow` returns `inSysWindow`
for any part of an accessory's window. `SystemClick` then drags it,
tracks its close box, brings it forward, or passes the click on.

**Scribble** (`apps68k/retro68/scribble`) is an original desk accessory,
built with Retro68 as a code resource (`--mac-flat`). It is a small
TextEdit note pad. Its header and five entry points are a few lines of
assembly language, and the rest is C. The build puts it in a `'dfil'`
file in `ninefold/Indigo Menu Items` on the card. Poster shows how an
application takes desk accessories:
* the Indigo menu with `AppendResMenu` and `OpenDeskAcc`;
* `inSysWindow` and `SystemClick`;
* an Edit menu that calls `SystemEdit` first;
* File > Close with `CloseDeskAcc`;
* `SystemTask`.

The host test runs Scribble in Poster, built for the 68k and for the
PowerPC. It checks these, in this order:
* it chooses Scribble from the Indigo menu;
* `FindWindow` returns `inSysWindow`;
* typing reaches the note;
* a click and a Shift-click select a word;
* Command-X cuts it and Command-V pastes it back, through `SystemEdit`;
* the window comes forward again when Scribble is chosen again;
* Command-W closes it;
* Poster quits with Scribble open.

Not done:
* an accessory's own menu (`dCtlMenu`, `accMenu`, `SystemMenu`);
* `accCursor`;
* the Prime and Status routines;
* the unit table (`UTableBase`);
* `SystemEvent` called by the application itself (it returns false);
* drivers that are not desk accessories.

![Scribble open in Poster, in QEMU](media/ninefold-057-scribble-qemu.png)

The Finder's own Indigo menu doesn't list desk accessories: they are 68k
code and need an application to run in. `accRun` is called, but no test
checks it. A PowerPC application opens them through InterfaceLib's
`OpenDeskAcc`, and they run on the 68k side, as on a Power Macintosh.

## Open Transport (0.58)

Since 0.58 68k applications can use the same Open Transport calls
PowerPC ones have had since 0.54 ([PPC.md](PPC.md#open-transport-054)):
the same 88 calls, answered by the same code
(`src/mac68k/opentransport.inc`) and Ninefold's own TCP/IP stack. It is
**not** Apple's Open Transport and has no Apple code.

**How a 68k program reaches it.** On a real Mac a 68k program linked
Apple's static Open Transport libraries from MPW, whose way into the
system was never published. Those libraries are Apple's and can't be
shipped, and Retro68 has no 68k Open Transport libraries at all. So
Ninefold has its own glue, `sdk68k/otglue68k.c`, written by
`tools/libglue68.py` (original): a C function for each call, under the
call's name, that widens the call's parameters into eight long words
and hands them, with its name, to Ninefold through an ordinary Device
Manager `_Control` call: reference number -66, `csCode` `'Nf'`,
`csParam` holding the name, the address of the parameters, and a long
word for the result. The glue knows each call's parameter widths
(16-bit `OTStructType` and `InetPort`, 8-bit `Boolean` and
`OTMemset`'s fill byte), because the 68k's C passes those in two bytes
of the stack. A wrong `csCode` gives `controlErr`; a name Ninefold
doesn't have ends the program with a message naming the call.

This means Open Transport works for 68k programs **built from source**
and linked with Ninefold's glue. A finished 68k program linked with
Apple's own libraries does not work: their calls go through Apple's
private entry points, which Ninefold doesn't have.

**Notifiers** on the 68k are Pascal routines, as the book declares
them (`pascal void MyNotifier(void *context, OTEventCode code,
OTResult result, void *cookie)`): Ninefold pushes the four parameters in
order and the notifier removes them. They run between slices of the
program's code, as on the PowerPC.

**Wire** (`apps68k/retro68/wire`, creator `NfWi`) is now built for the
68k as well as the PowerPC from the same source: its CMake file links
the glue instead of the PowerPC import libraries when Retro68 builds it
for the 68k. `test_mac68k` runs the 68k Wire through every check the
PowerPC one passes: the interface, a name looked up, a synchronous
blocking connection, a DNS question over UDP, the utilities, the
asynchronous notifier doing a whole connection, a listener whose
notifier accepts and echoes a caller, the errors, the Again button and
quitting with the listener closed. `make test` also checks that the
glue in the repository is the one `tools/libglue68.py` writes. Like the
PowerPC version, it has **not yet been tried on a real network**: QEMU's
Pi has no network card.

## Threads, FindFolder, colour icons and ssheven (0.59)

0.59 adds what a real Open Transport program, **ssheven** (an SSH client
by cy384, BSD-licensed), needed, and then runs it: built unmodified,
it logs in to an SSH server and works as a terminal. As before, none of
this is Apple's code.

**The Thread Manager for 68k applications.** The same 22 calls
PowerPC applications have had ([PPC.md](PPC.md#the-thread-manager)),
through the same kind of glue as Open Transport's: `sdk68k/threadsglue68k.c`,
written by `tools/libglue68.py`, hands each call by name to Ninefold's
library driver (`_Control`, reference number -66, now in
`src/mac68k/lib68.inc`). Each thread has its own 68k registers and
stack, and starts with the application's A5. Thread entry, scheduler,
switcher and terminator routines are Pascal routines, as the book
declares them. `Gestalt('thds')` says the Thread Manager is there.
**Loom** (`apps68k/retro68/loom`, original) runs Tally's thread checks
(cooperative threads taking turns, results, a thread's own floating
point) on the 68k; `test_mac68k` checks what it shows.

**FindFolder** (`_AliasDispatch`, selector 0, from *Inside Macintosh:
Files*): Ninefold's System Folder is ninefold/ on the boot volume, and
the special folders (Preferences, Indigo Menu Items, Extensions, Control
Panels, Startup Items, Fonts, Temporary Items, PrintMonitor Documents)
are folders in it, made when asked for with `kCreateFolder`. Other
volumes have no special folders (`fnfErr`). A host test runs it on the
card.

**Colour icons**: `GetCIcon`, `PlotCIcon` and `DisposeCIcon` (the
`'cicn'` resource as *Inside Macintosh: Imaging With QuickDraw*
describes it: the record, mask, one-bit icon, colour table and pixels).
`CopyBits` and `CopyMask` now take indexed (2-, 4- and 8-bit) and 16-bit
source PixMaps, so the icon is drawn through its own colour table and
mask. Every Retro68 sample now carries a `'cicn'` 128 of its icon
(`tools/icons.py`); Poster plots it, and the host test checks its
colours and that the mask leaves the picture behind it alone.

**Headers and glue for programs written for Apple's interfaces.**
Retro68's Multiversal Interfaces have no `OpenTransport.h`,
`OpenTptInternet.h`, `Threads.h` or `Folders.h`, and Apple's can't be
shipped. `sdk68k/include/` has original ones declaring what Ninefold
has, with values only from Ninefold's own sources and the books; a
`MacTypes.h` that adds names programs use and the Multiversal
Interfaces lack (the `k...CharCode` key names, `UnsignedWide` and
`Microseconds`, the 68k `gestalt...` CPU values, `fsRtDirID`); and
empty `Controls.h`, `Scrap.h` and `Script.h`, whose contents
`MacTypes.h` already brings in. `sdk68k/rincludes/` has a Rez template
for `'CNTL'` resources (`Controls.r`), and `sdk68k/toolboxglue68k.c`
`GetDblTime` and `GetCaretTime` (which read the low-memory globals, as
on a real Mac). `Gestalt` now answers `'otan'` (Open Transport and TCP
present and loaded) and `'otvr'` (1.3).

**Open Transport fix.** A synchronous `OTConnect` now waits for the
connection whatever the blocking mode, as *Networking With Open
Transport* describes it; only an asynchronous one returns at once with
`kOTNoDataErr`. Ninefold had returned at once for non-blocking
endpoints too, and ssheven, which connects synchronously after
`OTSetNonBlocking`, failed there. Wire's refused-connection check now
makes its endpoint asynchronous, as it should have.

**Dialog fix.** While a modal dialog was up, `ModalDialog` marked
another window's pending update as done without drawing it, so text a
program wrote behind the dialog was lost and only the part under the
dialog came back. Now such an update is left for the program, as on a
real Mac, and it draws the whole area once the dialog has gone.

**ssheven.** `compat/ssheven/build.sh` fetches ssheven at a fixed commit
(with libssh2, mbedTLS and libvterm, its submodules) into a folder
outside the repository and builds it with Retro68 for the 68k, using
the headers and glue above in place of Apple's MPW libraries. ssheven's
own code isn't changed and isn't in the repository. What was checked,
in the host harness with its TCP bridge to an SSH server on the same
computer (paramiko, user name and password): the connect and password
dialogs; the TCP connection; the SSH handshake (ECDH on P-256,
AES-256-CTR, HMAC-SHA2-256), in about two seconds of the harness's
clock; the host key dialog and saving the key in
ninefold/Preferences/known_hosts; password login; an xterm terminal and
shell; and typing a line and seeing the server's answer in its window.
See [COMPAT.md](COMPAT.md#ssheven-059) for what doesn't work yet.

## Pop-up menus, timers, notifications and colour patterns (0.60)

0.60 adds Toolbox pieces that open-source classic Mac programs
(ssheven, gray-brick, Clapkit, Geomys) call. All of it is Ninefold's
own code, written from *Inside Macintosh*; trap numbers, record layouts
and error codes are from the Multiversal Interfaces.

**Pop-up menu controls** (`popupMenuProc`, procID 1008 to 1023,
*Macintosh Toolbox Essentials* chapter 5): a title, a box with the
current item and a down triangle, Platinum-style. The control's private
data in `contrlData` is the menu handle and its ID, as the book has it,
then Ninefold's own title width and style. The variants are fixed width
(1), `AppendResMenu` of the resource type in the control's reference
value (4) and the window's font (8); the title's justification and style
are in the control's maximum. Clicking runs `PopUpMenuSelect` over the
box, and the chosen item becomes the control's value (part code 2,
Ninefold's own number). Its menu goes in the **hierarchical part of the
menu list** (`InsertMenu(m, hierMenu)`, -1), now kept: `GetMenuHandle`
finds those menus, `DeleteMenu` takes them out, and `GetMenuBar` /
`SetMenuBar` keep them. **`PopUpMenuSelect` is "sticky"** as on Mac OS
8 and 9: a quick click leaves the menu open for the next click to
choose from, and the arrow keys, Return and Escape work. ssheven's
Preferences dialog (its terminal colours and font size) works with it.

**The Time Manager and VBL tasks** (`InsTime`, `InsXTime`, `PrimeTime`,
`RmvTime`, `VInstall`, `VRemove`; *Inside Macintosh: Processes*,
chapters 3 and 4), in `src/mac68k/timemgr.inc`: delays in milliseconds
or (negated) microseconds, drift-free re-priming for `InsXTime` tasks,
the time left in `tmCount` after `RmvTime`, VBL tasks each tick. Tasks
run between the program's instructions (after each trap and when its
run loop polls), not at interrupt time. **Metronome**
(`apps68k/retro68/metronome`, original) checks them against the clock.

**The Notification Manager** (`NMInstall`, `NMRemove`; *Processes*,
chapter 5), in `src/mac68k/notify.inc`: a request's sound (the alert
sound for -1, or an `'snd '`), a mark (◊, MacRoman's lozenge) by the
program in the Application menu, its small icon alternating with the
Application menu's title every second, and an alert with its text,
which the desktop shows. The response routine runs once the alert is
dismissed (at once with none); -1 instead takes the request out. A
program that quits takes its requests with it. **Herald**
(`apps68k/retro68/herald`, original) checks the errors, the response
and `NMRemove`; in the host test no alert is shown. In QEMU, with Herald
opened at start-up, the desktop showed the alert with the request's
text, the Application menu's title alternated with the request's icon,
and after OK the response ran and Herald reported that all agree.

**Colour pixel patterns** (*Imaging With QuickDraw*, chapter 4):
`NewPixPat`, `DisposePixPat`, `CopyPixPat`, `MakeRGBPat`, `PenPixPat`,
`BackPixPat` and `FillCRect`, `FillCOval`, `FillCRoundRect`,
`FillCArc`, `FillCRgn`, `FillCPoly`. An RGB pattern (`MakeRGBPat`,
type 2) draws in its colour, as the pen or background pattern or with
the `FillC...` calls; any other pixel pattern draws its one-bit
pattern (`pat1Data`) in the port's colours. `GetPixPat` (`'ppat'`
resources) and patterns of pixels are not there yet.

**Smaller things.** `Entry2Index` (`_PaletteDispatch` 0). MacTCP
completion routines now get their parameter block on the stack as well
as in A0, so routines declared in C as Apple's later `MacTCP.h` has
them work. More original headers in `sdk68k/include/` for programs
written for Apple's interfaces: `Patches.h`, `Palettes.h`,
`Retrace.h`, `MacWindows.h`, `AppleTalk.h`, `Appearance.h` (Ninefold has
no Appearance Manager for 68k programs and doesn't answer Gestalt
`'appr'`; the two theme calls return `unimpErr`), `MacTCP.h` (the
completion routine's type, `ip_addrbytes`), and in `MacTypes.h` names
such as `MenuID`, `ControlPartCode` and `kInsertHierarchicalMenu`; the
values are the books' or Ninefold's own, as each header says. What
these did for real programs is in [COMPAT.md](COMPAT.md#060).

## Styled TextEdit, pixel patterns and the Drag Manager (0.61)

0.61 fills three gaps in Ninefold's own Toolbox that programs ran into.
All of it is Ninefold's own code, written from *Inside Macintosh*; the
record layouts, selectors, error codes and constants are from the
Multiversal Interfaces.

**Styled TextEdit** (*Inside Macintosh: Text*, chapter 2), in
`src/toolbox/textedit.c`: `TEStyleNew` makes a styled record, laid out as
the book has it: `txSize` is -1, the four bytes at `txFont` hold the
handle to a `TEStyleRec` (its style runs), which points to a table of
`STElement`s (each style with the number of runs using it and its
height and ascent), a line-height table and the null style. Text is
measured, wrapped and drawn run by run, each in its font, style, size
and colour, and each line is as tall as the tallest style on it (a
program that puts a fixed `lineHeight` in the record, not -1, gets that
for every line). `_TEDispatch` now does the work:

- `TESetStyle` with `doFont`, `doFace`, `doSize`, `doColor`, `addSize`
  and `doToggle`; with an empty selection it sets the null style, which
  what is typed next takes (any new selection forgets it). Otherwise
  typed text takes the style of the character before it.
- `TEReplaceStyle`, `TEGetStyle`, `TEContinuousStyle` (the styles all
  of the selection has; size, font or colour that vary are taken out
  of the mode), `TENumStyles`, `TEGetHeight`.
- The style scrap: `TECopy` also puts an `StScrpRec` on the desk scrap
  as `'styl'`, `TEStylePaste` pastes text with it, and
  `TEGetStyleScrapHandle`, `TEStyleInsert`, `TEUseStyleScrap`,
  `TEGetStyleHandle` and `TESetStyleHandle` work with it.

What is Ninefold's reading of the book: `doFace` adds the given styles
to those the text has (plain takes them all away), and with `doToggle`
takes them away instead when all the selection has them already.
`TEGetStyle`'s line height and ascent are the style's. Records made with
`TENew` are unchanged. The host test (`test_dialogs`) checks runs,
heights, widths, toggling, the null style, colour, the style scrap and
deleting; ArtfulType now shows its Markdown's bold text and headings
from its own style runs ([COMPAT.md](COMPAT.md#061)).

**Pixel patterns from resources** (*Imaging With QuickDraw*, chapter
4): `GetPixPat` reads a `'ppat'` resource (the `PixPat`, its `PixMap`,
the pixels and colour table, with offsets from the resource's start, as
the book describes), checked before use, and full pixel patterns of 1,
2, 4, 8, 16 and 32 bits now draw their own pixels, tiled, as the pen and
background pattern and with the `FillC...` calls (`patXor` inverts where
the pattern isn't white). Ninefold's own limits: a pattern's pixels are
drawn this way into 32-bit ports (the screen and colour offscreen
worlds) and when they are at most 64 by 64; otherwise the pattern's
one-bit `pat1Data` is used, as before.

**The Drag Manager** (*Inside Macintosh: Drag and Drop*), in
`src/mac68k/dragmgr.inc`: `_DragDispatch` ($ABED) with the selector in
D0, all 39 calls the Multiversal Interfaces declare (`DragMgr.yaml`;
that file says where its selector numbers come from), and Gestalt
`'drag'` with bit 0 (`gestaltDragMgrPresent`) set. A drag has items with
flavours; a flavour added without data is promised, and the drag's send
procedure is asked for it when `GetFlavorData` (or
`GetFlavorDataSize`) wants it. Tracking and receive handlers belong to
one window or to all a program's windows. `TrackDrag` follows the mouse
with a gray outline of the drag's region, sends the window under it
enter handler, enter window, in window (as the mouse moves), leave
window and leave handler, and on release calls its receive handlers
(the window's own first) until one returns `noErr`.
`ShowDragHilite`/`HideDragHilite` invert a frame three pixels wide
inside or outside a region; `DragPreScroll`, `DragPostScroll` and
`UpdateDragHilite` keep it right while a window scrolls. Also
`GetDragAttributes`, `GetDragMouse`, `GetDragOrigin`,
`GetDragModifiers`, item bounds, the drop location and
`WaitMouseMoved`.

What is Ninefold's own: in 0.61 drags went only between the windows of
the program that started them (since 0.62 they go to other programs and
the Finder: see the next section). The
outline is always the gray outline: a drag's image and its drawing and
input procedures are kept but not called. `WaitMouseMoved` counts 4
pixels as a move. `ZoomRects` and `ZoomRegion` draw nothing. **Porter**
(`apps68k/retro68/porter`, original) checks the calls and their errors,
and its crate is dragged into its Dock window in the host test (the five
tracking messages, the promised flavour given once, the attributes) and
onto the desktop, where it isn't accepted. In QEMU, with Porter opened
at start-up and the crate dragged with the serial mouse, the gray
outline followed the mouse, the Dock showed its highlight, and the drop
was taken.

## Drags between programs and with the Finder (0.62)

In 0.61 a drag stayed in the program that started it. Since 0.62 it
goes wherever the mouse takes it, as *Inside Macintosh: Drag and Drop*
describes, in `src/mac68k/dragmgr.inc`, with the Process Manager
(`src/toolbox/process.c`) and the Finder (`src/ui/desktop.c`,
`src/ui/files.c`):

- **Between programs.** The drags of all programs are in one table, so
  any program the drag passes over can read it with the same `DragRef`.
  The tracking and receive handlers of the window under the mouse are
  called whichever program's it is, and they run *as that program*: the
  Process Manager makes it the current process (its port, resource
  files, heap and low memory, so its A5 world, `NewPtr` and the Toolbox
  calls it makes are its own) while they run, on the stack of the
  program that drags, and puts the dragging program back afterwards; no
  process runs in between. A promised flavour is asked for in the
  program that made the drag, the same way. `GetDragAttributes`'s
  `kDragInsideSenderApplication` is set only over the sender's windows.
  If a program crashes in a handler, it ends the next time it runs.
- **Dropped on the Finder** (the Files window, a folder or volume icon
  in it, or a volume's icon on the desktop): the drop location becomes
  the folder, then for each item the Finder takes its `flavorTypeHFS`
  (`'hfs '`) file - moved there on the same volume, copied from another,
  as with the Finder's own drags - or, for a `flavorTypePromiseHFS`
  (`'phfs'`) item, asks for the promised flavour, which the program
  gives after making the file at the drop location; else it saves the
  item's `'TEXT'` as a text clipping, named by its `'clnm'` flavour.
  `TrackDrag` returns at once; the Finder moves the files in its own
  time (within a second).
- **The Finder's drags.** Dragging icons in the Files window is a Drag
  Manager drag with a `flavorTypeHFS` item for each file (its type,
  creator, Finder flags and FSSpec), so a program's window can take
  files; dropped anywhere else, the Finder does what it did before.

What is Ninefold's own: the drop location the Finder gives is a `'fss '`
descriptor (the folder's FSSpec) where a Mac's Finder gives an alias, and
the Drag Manager disposes of it with the drag. A text clipping is a
plain text document (type `'TEXT'`, creator `'????'`), "Clipping" if the
drag has no name for it, which the Finder opens itself. Since 0.69 a
drop on the desktop itself goes in the Desktop Folder, whose items the
desktop shows (see [FILESYSTEM.md](FILESYSTEM.md#in-the-desktop)); a
folder on the desktop is a drop target like one in a window. The Finder
takes one drop at a time. Since 0.68 the Bin takes a drag's files
(`flavorTypeHFS` items): each goes in its own volume's Bin, as if
dragged there in the Finder, so Put Away brings it back; text and other
flavours are not taken there, and the Bin is not framed for them.
Since 0.67 it frames where a program's drag would go while the drag is
over it: the folder or volume icon under the mouse (its row, in the list
view), else the Files window's whole list, or a volume's desktop icon
(or the Bin's, for a drag with files);
the frame goes when the drag moves on or is dropped.

![Porter's crate over a folder in the Finder, which frames it](media/ninefold-067-finder-drop-frame.png)

Since 0.66 native
Ninefold programs (the ELF ones) take part too, with the same Drag
Manager ([NATIVE.md](NATIVE.md#drag-and-drop-066)).

**Porter** takes another Porter's crate, and a file from the Finder, in
its Dock, and gives the Finder a clipping and a manifest it promised.
The host test runs two Porters and a stand-in Finder: the crate goes
from Porter 1 into Porter 2's Dock (Porter 2's five tracking messages
and receive handler run as Porter 2, Porter 1's send procedure as
Porter 1), onto the Finder (the clipping "Crate cargo", and the manifest
Porter 1 makes in the drop location), and the Finder's drag of the
manifest goes into Porter 2's Dock. In QEMU, the crate dropped on the
Files window became "Crate cargo" and "Crate manifest" on the card, and
"Crate manifest" dragged from the Files window into Porter's Dock was
taken, with the Dock's highlight showing on the way.

## Fonts by their classic names (0.63)

Programs written for the Mac ask for fonts by name: `GetFNum("\pTimes")`
and then `TextFont` with the number. Ninefold has no fonts by Apple's
names, so until 0.63 `GetFNum` gave 0, the system font, which has one
size and no italic. Since 0.63 a name Ninefold has no family by finds
the Ninefold family that plays its role:

| Asked for | Gets |
|---|---|
| Chicago, Charcoal | Ninefold System (0) |
| New York, Palatino | Ninefold Book (2) |
| Geneva | Ninefold Sans (3) |
| Monaco | Ninefold Mono (4) |
| Times, Times New Roman | Ninefold Serif (20) |
| Helvetica, Arial | Ninefold Grotesque (21) |
| Courier, Courier New | Ninefold Typewriter (22) |

This table is Ninefold's own choice. No Apple fonts are included: the
families are Ninefold's renderings of fonts under the SIL Open Font
License (see [TOOLBOX.md](TOOLBOX.md#ninefolds-fonts)). Names are
compared without case, as `GetFNum` compares family names. A family
installed under the name itself comes first, and `GetFontName` still
gives the Ninefold name. Liberation Serif, Sans and Mono have the widths
of Times New Roman, Arial and Courier New, so text laid out for those
fits.

The Font Manager doesn't scale strikes: it takes the nearest size the
family has, the larger on a tie. Headings asked for at 26 or 30 points
got 24, the largest strike, so 0.63 adds 30 and 36 point strikes
(plain, bold, italic) to Ninefold Sans, Serif, Grotesque and Book.
`System.rsrc` grows from 1.5 MB to 2.9 MB.

ArtfulType, unchanged, now shows what it sets: its body in Ninefold
Serif (it asks for Times), italic in the serif's italic, code in
Ninefold Mono (Monaco), and headings at 30 and 24 points. The host test
checks `GetFNum` with the classic names, with other cases, a name
Ninefold has no role for (Zapf Chancery: 0) and part of a name (0), and
checks that the new strikes are there with `RealFont`.

## Memory (R3)

Each 68k program gets a heap of its own, as on a Mac (*Inside Macintosh:
Memory*, ch. 1): a zone in a block of the system heap, as big as its
`'SIZE'` resource's preferred size, plus room for its stack and A5
world. Its code segments, its resources and everything it allocates go
there, and the Process Manager frees it all at once when the program
quits or crashes (the serial log says how much was left in it).
`ApplicationZone`, `GetZone` and the low-memory `ApplZone` and `TheZone`
name it while the program runs; `SetZone` takes only a real zone
(`memAZErr` otherwise); `MoreMasters` adds master pointers.
`NewPtr`, `NewHandle` and `ReallocateHandle` with the SYS bit
(`NewPtrSys`, `NewHandleSys`...) allocate in the system heap.

What must outlive a program is made in the system heap: the desk scrap,
TextEdit's scrap, and Apple events and replies sent to other programs
(the Process Manager copies them there on the way, so a reply survives
its sender quitting).

**Checking what programs pass.** The Memory Manager checks every handle
and pointer before it changes anything. A handle must be a master
pointer in use, whose block points back at it; an empty one must lie in a
block of master pointers and not be on the free list. A pointer must be
the start of a nonrelocatable block, not a block of master pointers and
not the block a heap lives in. Anything else (a handle disposed of
twice, a pointer into a block, a random number) is refused with
`memWZErr` and the zone is left alone. The first refusal of a program is
reported in the serial log; the program goes on, because many Mac
programs got away with such calls.

**Guest memory is confined.** Every access the Toolbox makes to guest
memory (`rd8`...`wr32`, `G`) is checked against its size. An address
outside it is redirected to guest address 0 and counted; when that
happens during a trap, the program is ended with "it gave the Toolbox an
address outside its memory", and the Toolbox goes on. A copy that starts
inside guest memory and runs a little past its end stays in 64 KB of
slack the kernel allocates after it.

## Definition procedures

Windows, controls and menus are drawn by Ninefold's own Platinum-style
definitions, unless an application brings its own (8f):

* **Windows:** a window whose definition ID (`procID >> 4`) is not 0 or 1
  uses the `'WDEF'` of that ID, if the application has one. It gets the
  documented messages: `wNew` and `wDispose`, `wCalcRgns` (it sets the
  structure and content regions), `wDraw` (the frame; with a part code, to
  highlight a box), `wHit` (for `FindWindow`, `TrackGoAway`, `TrackBox`),
  `wGrow` (the outline `GrowWindow` drags) and `wDrawGIcon`.
* **Controls:** a control whose definition ID is none of the built-in ones
  (push buttons, check boxes, radio buttons, scroll bars, progress bars,
  separators, group boxes) uses the `'CDEF'` of that ID: `initCntl`,
  `dispCntl`, `drawCntl`, `testCntl` (for `TestControl`, `FindControl`,
  `TrackControl`) and, for its indicator, `dragCntl` (if it drags it
  itself), or `thumbCntl` and `calcCRgns` for the gray outline the Control
  Manager drags, then `posCntl` to move it there.
* **Menus:** a `'MENU'` that names an `'MDEF'` (or a menu whose `menuProc`
  the application sets to one) is sized (`mSizeMsg`), drawn inside its
  frame and shadow (`mDrawMsg`) and tracked (`mChooseMsg`) by it. The
  keyboard can't move through such a menu; Command-key equivalents work,
  from the item data.

Each definition is called as a Pascal function on the application's own
stack, with its A5 world, so it can call the Toolbox (even the routine
that called it). `contrlDefProc` and `windowDefProc` keep the definition
ID, not a handle, as they always have in Ninefold; the handle is kept
with the window or control.

## Tests

`make test` runs `tests/host/test_mac68k.c` on the host, with the
native Toolbox:

* hand-assembled programs (`tests/host/mk_mac68k_tests.py`) for memory
  traps, a call into a second segment through the jump table, `TickCount`,
  `Gestalt`, trap addresses, `NumToString`/`StringToNum`, and `Alert`
  with a 68k filter procedure that chooses the button;
* a hand-assembled `'WDEF'`, `'CDEF'` and `'MDEF'` (8f) that count the
  messages they get: the window's regions are the `'WDEF'`'s, so
  `FindWindow` gives its part inside them and `inDesk` outside; the
  `'CDEF'` paints its control (read back with `GetPixel`) and answers
  `TestControl`; the `'MDEF'` sizes its menu, and a scripted press, drag
  and release on it make `MenuSelect` return the item it chose;
* three that must end with the right message: an illegal instruction, a
  trap Ninefold lacks (`_Launch`, since 8j) and a
  bus error; and a File Manager call that must
  return its error in D0 and `ioResult` and carry on;
* Hello 68k itself (when clang could build it): its window opens, its
  text is drawn, a scripted click leaves a purple mark, and Command-Q
  quits it;
* a dialog program: `SetDialogItem` gives an item a new type, handle
  and box, and `GetDialogItem` reads them back (8e: the dispatcher used
  to read these parameters two bytes off, which crashed the host);
* Jotter, on a card image with the real FAT driver: it opens the document
  given to it as the Finder does, Command-S saves it in place (with its
  LF line ends), a new document goes through the Save dialog (typed
  name, Return) to a `TEXT`/`NfJt` file, and the Open dialog (typing
  "jot", Return) opens the first again. Saving also writes the
  document's `'JSTA'` resource (window position and selection) into its
  resource fork, read back here with `tools/rsrc.py`'s reader, and
  reopening the document restores the selection and keeps the Finder
  info;
* Almanac (when `RETRO68` is set): a click on February and a Shift-click
  on May select four months, a double-click on July selects it alone, the
  scroll bar's arrow scrolls the list a row, and Command-Q quits;
* Interest, Plotter and Gazette (when `RETRO68` is set): their results,
  line by line. Gazette's ten lines check the calls of 8i through
  Retro68's own glue (above);
* Courier (when `RETRO68` is set): its `'SIZE'` makes it aware, its five
  lines (above) are checked, it is sent Open Documents for a document on
  the card while it runs and lists it, and Command-Q quits it through its
  quit handler;
* Telegraph and Courier together (8k, when `RETRO68` is set): the test
  plays the Process Manager, with Courier as process 1, Telegraph as
  process 2 and a stand-in Finder. Courier runs while Telegraph waits in
  `AESend`, with the current process, port and resource file switched as
  the kernel switches them. Telegraph finds Courier by signature. Its
  ping comes back answered, and its note reaches Courier, which shows it
  with Telegraph's name. The Finder gets Open Documents with the letter's
  path, and Telegraph sees the Finder's reply. Courier answers Quit
  Application and quits, after which Telegraph sees it gone and its ping
  gets `procNotFound`. Before each application the test closes the
  last one's windows and clears the menu bar, as the Process Manager does
  when an application ends: a window left behind would ask for updates
  forever.

`tests/host/test_aem.c` tests the Apple Event Manager's data model by
itself: descriptors, coercions, lists, records, keyed and numbered
items, replacing and deleting, Apple events and their attributes, and
`keyMissedKeywordAttr`.

`tests/host/test_resource.c` writes resources (add, change, rename,
remove, attributes, unique IDs, read-only files) and
`check_rsrc_written.py` reads the result with `tools/rsrc.py`;
`tests/host/test_picture.c` tests pictures (see
[TOOLBOX.md](TOOLBOX.md)).

`tests/host/test_filemgr.c` tests the File Manager by itself on the
sample card and its HFS Plus disk image: volumes, opening, reading and
writing at positions, newline mode, create, delete, rename, move,
exchange, the catalog in order, long names, working directories, HFS
being read-only, and files written back when an application ends; then
`fsck.fat` checks the card.

It also checks that `src/mac68k/traps_gen.inc` matches the trap table.
In QEMU, Hello 68k was opened from the Finder, took clicks, and quit from
its File menu. For 8c, Jotter was opened from the Finder, given text and
saved through the Save dialog into Applications; after a reboot the
saved note was on the card (CR line ends, `TEXT`/`NfJt` in its
AppleDouble file, checked with mtools) with Jotter's document icon, a
double-click on it opened it in Jotter, the Open dialog listed only text
files, Save As made a second note, and the Finder's window showed it as
soon as Jotter quit. For 8d, Jotter was opened from the Finder and its
About box (*Indigo menu > About Jotter…*) drew its `'PICT'` through the
Dialog Manager's picture item, as in the screenshot above. Jotter's
`'JSTA'` resource writing is checked by the host test, not in QEMU. For
8e, Almanac was opened from the Finder; a drag from February to May
selected four months, a double-click on July opened it, the scroll arrow
scrolled the list, and *File > Quit* returned to the Finder, as in the
screenshot above. For 8f, Swatches was opened from the Finder: its
Colour menu showed its swatches and highlighted the one under the
pointer, choosing green coloured the sample, dragging the knob moved a
gray outline and then the knob (80% to 41%), and a click to its right
added ten (51%), as in the screenshot above. This found a Process Manager
bug, fixed in 8f: a click on an open menu over the desktop went to the
Finder instead of the application that owned the menu. For 8g,
Interest was opened from the Finder and showed its four results for the
amount, rate and years it starts with; typing 250000 and Return gave
1580.17 a month, 568861.22 in all, 318861.22 of interest and 1747949.49
saved, the exact values rounded to cents, as in the screenshot above
([SANE.md](SANE.md#how-it-was-checked)). For 8h, Plotter was opened
from the Finder and showed 1.414213562373, 3.141592653590,
1.381773290676 and 2.718281828459 (each the true value rounded to
twelve places) and 1618 points in the set, the count the host test gets
from the same arithmetic on the x87, and drew the set, as in the
screenshot above. For 8i, Gazette was opened from the Finder and showed
the same lines as in the host test, except that the Process Manager
listed two processes (the Finder and Gazette), as in the screenshot
above. For 8j, Courier was opened from the Finder and showed its five
lines; then, with Courier still running, "Letter for Courier" was opened
from Mac Documents in the Finder. Courier came forward and listed it from
the Open Documents event, as in the screenshot above. This found a
Process Manager bug, fixed in 8j: a dialog left open when an application
ended was disposed of as a plain window, so the Dialog Manager kept a
note of it, and the next application's `SetDialogItemText` read freed
memory. For 8k, Courier and then Telegraph were opened from the Finder.
Telegraph's ping came back from Courier, its note appeared in Courier
with Telegraph's name (as in the screenshot above), and its Open Letter
made the Finder open the letter in Courier, which came forward and
listed it. With Telegraph alone, Open Letter started Courier with the
letter, and Quit Courier ended it. Telegraph then said Courier wasn't
running. Shut Down with both running asked each to quit, both ended,
and the machine shut down. With Notes (a native application) running,
Shut Down was cancelled, with an alert saying that "Notes" can't be
asked to quit, and nothing was sent to Courier.
* Relay (0.55; `NINEFOLD_RELAY`), over a made-up network in the test
  (a web server at 10.0.0.80, a router that refuses, a caller on port
  7007): the driver and its address, the synchronous client, the
  asynchronous one with its completions and ASR, the server's echo, the
  three errors, Connect again, and every connection closed after
  Command-Q;

## Limits

* **Files, not everything:** HFS volumes are read-only, and so are
  MacBinary files and resources kept in a data fork (as the ROM and
  System files are), so their resources can't be changed there. An
  application's own file is opened read-only too. Asynchronous
  File Manager calls complete at once and their completion routines are
  not called. File locking is not kept (FAT has none). Standard File
  ignores dialog hooks, modal filters and custom items. A document opened
  in the Finder while its 68k application already runs reaches it only
  if it takes Apple events (8j); otherwise the application is just
  brought forward.
* Printing makes PDF files only; there are no printer drivers, no
  spooling and no custom items in the print dialogs. Colour QuickDraw's
  screen is one fixed 32-bit device: `SetDepth` fails, palettes don't
  animate, and graphics worlds are 1 or 32 bits deep. Apple events (8j, 8k) go between 68k applications that take
  them and the Finder on this computer, but there is no Apple Event
  Object Model and no scripting. Restart and Shut Down are cancelled
  while an application that can't be asked to quit is open. Dates, times and sorting follow the United States
  conventions unless the application brings its own `'itl0'`/`'itl1'`.
* **Definitions:** 68k `'WDEF'`s, `'CDEF'`s, `'MDEF'`s and `'LDEF'`s are
  called, with the messages listed in
  [Definition procedures](#definition-procedures): not `autoTrack`, not
  the 32-bit region messages `calcCntlRgn` and `calcThumbRgn` (regions
  are asked for with `calcCRgns`), and no pop-up (`mPopUpMsg`) or
  hierarchical menus. Ninefold locks a definition's resource while the
  window, control or menu uses it.
* **Black-and-white ports** keep only the eight basic QuickDraw colours
  in `fgColor`/`bkColor`, as on a Mac; RGB colours set on them are kept
  beside the port, so Ninefold still draws them in colour.
* **Floating point**: the 68881/68882 coprocessor is there since 8h,
  without exception traps and with the other differences listed in
  [M68K.md](M68K.md#the-floating-point-coprocessor-milestone-8h), and
  the 68040's own instructions since 0.56, with the 68020's exception
  frames ([M68K.md](M68K.md#the-68040-056)). SANE (`Pack4`, `Pack5`) is there since 8g,
  with the differences listed in [SANE.md](SANE.md#what-is-uncertain);
  its halts are never taken.
* **Not every Toolbox call is there.** A trap Ninefold lacks ends the
  program with a message that names it (`tools/traps68k.py` has the
  table). Pictures read regions as their bounding box and skip
  QuickTime-compressed images ([TOOLBOX.md](TOOLBOX.md)).
* **A fixed heap.** Each program's heap is as big as its `'SIZE'`
  resource prefers (128 KB to 8 MB, 1 MB without one), and does not
  grow: `SetApplLimit` and `MaxApplZone` don't change it.
* **Protection is partial.** All programs share one address space, as on
  a Mac, so a program's own 68k code can still write over another's data
  or the Toolbox's. What R3 protects is the system from what programs
  *pass* it (see [Memory](#memory-r3)). A window or dialog pointer that
  is not one is still used as it is, inside guest memory.
* **Far-model segments** (32-bit jump tables) and `'DATA'`-initialised
  globals the Segment Loader would set up are not loaded. Retro68
  applications set up their own and run; applications built with MPW or
  THINK C have not been tried.
* **Speed.** Since 0.53 most 68k code is translated to ARM code as it
  runs ([M68K.md](M68K.md#the-translator-053)); what the translator
  leaves (the FPU, bit fields, 32-bit multiplies and divides, shifts by
  a register, BCD and a few more) goes through the interpreter one
  instruction at a time. Programs that spend their time in those run
  slower. No game has been measured against a real Mac.
* **No battery clock**, as above: after a power-off the time is behind
  until it is set again.
