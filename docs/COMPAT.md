# Real programs: compatibility

Ninefold's samples are written for it, so they only show that what was
built works. This page is about programs written by other people for
real Macs: open-source classic Mac applications built with Retro68.

None of their code is in this repository. They are fetched at the
commits below, from their authors' repositories on GitHub, to try them.

## The programs (December 2026)

| Program | What it is | Licence | Commit |
|---|---|---|---|
| [ArtfulType](https://github.com/ActionRetro/ArtfulType) | Markdown writing app, 68k | GPL-3.0 | 7cc0b04 |
| [BigMaclock](https://github.com/retrotheory/BigMaclock) | Desk clock | MIT | a1b3e32 |
| [Geomys](https://github.com/ecliptik/geomys) | Gopher browser, 68k | ISC | 846cce7 |
| [gray-brick](https://github.com/mlaux/gray-brick) | Game Boy emulator for System 6 | GPL-3.0 | a958ed2 |
| [Clapkit](https://github.com/macinlink/clapkit) | Application framework and its example | LGPL-3.0 | 9beb5fd |
| [ssheven](https://github.com/cy384/ssheven) | SSH client, System 7 to 9 | BSD-2-Clause | 7d599d6 |

## Step 1: what they call (read from their source)

Each program's C sources were searched for every Toolbox and OS routine
that the Multiversal Interfaces define with a trap, leaving out bundled
libraries (libvterm, libssh2, mbedtls) and gray-brick's host-side tools.
Each routine was then looked up in Ninefold's trap table
(`tools/traps68k.py`) and dispatcher. This finds the calls a program
*can* make, not the ones it makes on a given run. It says nothing about
behaviour.

| Program | Toolbox calls used | Missing in Ninefold |
|---|---|---|
| ArtfulType | 94 | `TEGetHeight`; `TEGetStyle`/`TESetStyle` (styled TextEdit: there since 0.61) |
| BigMaclock | 81 | `OpenPort` |
| ssheven | 92 | `FindFolder`, `GetScriptManagerVariable`, `BlockMoveData`; Open Transport for 68k code |
| gray-brick | 134 | the Time Manager (`InsTime`, `PrimeTime`, `RmvTime`), VBL tasks (`VInstall`, `VRemove`), `SndPlayDoubleBuffer`, `GetCIcon`, `Entry2Index` (all there since 0.60) |
| Clapkit | 167 | colour icons (`GetCIcon`, `PlotCIcon`, `DisposeCIcon`), pixel patterns (`NewPixPat`, `MakeRGBPat`, `FillCRect`, `DisposePixPat`: there since 0.60), `OpenPort`, `FindFolder`, `TEGetHeight`, `TESetStyle` (styled TextEdit: since 0.61), `TEAutoView`; `NewRoutineDescriptor` on 68k |
| Geomys | 265 | the Drag Manager (there since 0.61), the Notification Manager (`NMInstall`, `NMRemove`: there since 0.60), `LaunchApplication`, `FindFolder`, colour icons, `GetAuxWin`, `SetItemIcon` |

Calls that turned up in this search but that Ninefold does handle under
another name or as glue (`CountMItems`, `NewPtrClear`, the `PB...Sync`
forms, the Apple Event Manager's) are left out.

The calls that come up most often are `FindFolder` (in three programs),
colour icons (three) and `OpenPort` and `TEGetHeight` (two each).
Ninefold has all of these now: `OpenPort` and `TEGetHeight` from the
fixes in step 2 below, `FindFolder` and colour icons since
0.59.

## Step 2: building and running them

Each program was built once with Retro68's own CMake files, as its
author ships them, outside this repository. The built applications were
then run in the host harness, which can run a program from elsewhere,
trace its Toolbox calls, type into it and take a screenshot:

```
NINEFOLD_TRY_ONLY=1 [NINEFOLD_TRY_TRACE=1] [NINEFOLD_TRY_TYPE="text"] \
NINEFOLD_TRY=Name=path/to/Name.ad[:Name2=...] \
build/tests/test_mac68k build/ROM.rsrc build/System.rsrc build/tests/mac68k
```

| Program | Built? | First run on Ninefold | Fixed in Ninefold | Now |
|---|---|---|---|---|
| ArtfulType | yes | crashed in `SetCursor(GetCursor(watchCursor))`: there were no system cursors, and `SetCursor(NULL)` was not checked; then stopped on `_TEDispatch` once typed into | system cursors `CURS` 1 to 4 (original drawings), `SetCursor(NULL)` ignored, the styled TextEdit calls (`_TEDispatch`) for a monostyled record; styled TextEdit (0.61) | runs, takes typing, shows Markdown headings and inline bold from its own style runs, asks to save on Quit |
| BigMaclock | yes | stopped on `OpenPort` | `OpenPort` and `InitPort` | runs and draws its full-screen start-up picture |
| Geomys | yes (0.64) | | the Notification Manager; `sdk68k/include/MacTCP.h` (0.60); MacTCP's UDP (0.64) | builds with one of GCC's newer errors made a warning again (since 0.65; two in 0.64); in the host test it looks up a name over UDP, connects with TCP and shows a Gopher menu ([0.64](#064)) |
| gray-brick | its code, yes (0.60); its resources, no | | the Time Manager and VBL tasks, `Entry2Index`, `SetPalette` glue; `sdk68k/include` headers for the Apple names it uses (`Patches.h`, `Palettes.h`, `Retrace.h`, `ok`/`cancel`, `KeyMap`, `HGetVol`, `DirCreate`, `TimerUPP`, `true32b`, `initMono`...) | its C code compiles and links unmodified (with `-Wno-error=incompatible-pointer-types`, for its pascal procedures given as `ProcPtr`); its `resources.r` needs Apple's later Rez templates (`ALRT`/`DLOG` by `*_RezTemplateVersion`, `SIZE` with `notDisplayManagerAware`, `'kind'`), which the Multiversal ones don't have and whose layouts Ninefold hasn't a source for; not run |
| Clapkit | yes (0.65) | | colour pixel patterns; `sdk68k/include` headers for Apple's later names (0.60, 0.64); MacTCP's name resolver and `AddressXlation.h` (0.65) | builds with `-fpermissive` and two forced includes; its example connects to a web server by name in the host test ([0.65](#065)) |
| ssheven | yes, unmodified, with `compat/ssheven/build.sh` (0.59) | after 0.58: no Open Transport headers or libraries to build with; then `Gestalt('otan')` unanswered, a synchronous non-blocking `OTConnect` returning at once, a lost redraw behind a dialog | the Thread Manager for 68k code, `FindFolder`, `sdk68k/include` headers and glue, `Gestalt('otan')`/`('otvr')`, `OTConnect`, `ModalDialog` updates | logs in to an SSH server and works as a terminal ([below](#ssheven-059)) |

What the TextEdit calls do: until 0.60 Ninefold's TextEdit kept one
font, style and size for a whole record, so ArtfulType edited but the
styling it asked for inside a line did not show. Since 0.61 `TEStyleNew`
makes a styled record and `_TEDispatch` does the work
([MAC68K.md](MAC68K.md#styled-textedit-pixel-patterns-and-the-drag-manager-061));
see [0.61](#061) for what ArtfulType shows now.

In the harness, when a program waits in a dialog with no input to come,
Return and Escape are pressed in turn. ArtfulType's Save dialog has no
folder to save in there (the program was opened from outside Ninefold's
disks), so it is cancelled and ArtfulType keeps running; on a real
Ninefold disk it saves in the program's folder.

### ssheven (0.59)

ssheven is built by `compat/ssheven/build.sh RETRO68_TOOLCHAIN WORKDIR`,
which fetches it at commit 7d599d6 with its submodules into WORKDIR and
builds it there; nothing of ssheven is in the repository. Its build
expects Apple's MPW Open Transport libraries and Apple's headers;
instead it gets Ninefold's own (`sdk68k/include`, `sdk68k/rincludes`, the
Open Transport, Thread Manager and Toolbox glue) and a few empty
stand-in libraries. Thirteen Open Transport event names, and four
provider event names, appear only in ssheven's debug output and have no
value in any source Ninefold works from: `compat/ssheven/ninefold-ssheven.h`
gives them placeholder values (0x4E460001 on), which are **not**
Apple's. Its debug output would name them wrongly, and the one used
elsewhere, `T_RESET` (a `case` in its event handling), can't match an
event; Ninefold's Open Transport never reports one anyway.

Run in the host harness against an SSH server on the same computer
(through `NINEFOLD_TCP_BRIDGE`), ssheven connects, does the SSH
handshake, shows its host key dialog and saves the key, logs in with a
password, opens an xterm terminal and a shell, and shows what the
server sends back to what is typed. Not working or not tried yet:

- **Quitting while connected** ends with "it used memory that isn't
  there" in vterm. ssheven's `ssh_read` keeps libssh2's result in a
  `size_t`, so the error it gets while closing becomes a length of
  millions of bytes. On a real 68k Mac, with no memory protection, the
  stray read usually passes unnoticed; Ninefold stops the program. It is
  ssheven's (one word: `ssize_t`); Ninefold doesn't change its code.
  Disconnecting (Command-D) goes through the same code, so probably
  ends the same way; not tried on its own.
- Its **Preferences** dialog works since 0.60, which has pop-up menu
  controls (`popupMenuProc`): its colour and font size pop-ups show
  and choose.
- Key authentication, and anything on the Pi itself: QEMU's Pi has no
  network card, so ssheven has run only in the host harness.

The harness's typing (`NINEFOLD_TRY_TYPE`) grew for this: `_` waits a
little, `~` longer, `{x,y}` clicks there, and `@` saves the screen as
`try-NAME-1`, `-2`...; the whole script is given at once, since a
program in a modal dialog's loop doesn't come back to the harness
between steps. With `NINEFOLD_TRY_ONLY` the card image is mounted, so
programs have a System Folder; `kill -USR1` saves the screen of a
program that seems stuck and lists its last calls.

### 0.60

0.60 added what gray-brick, Clapkit and Geomys call that Ninefold
lacked (see [MAC68K.md](MAC68K.md#pop-up-menus-timers-notifications-and-colour-patterns-060))
and tried building them again. Their code is unchanged; what changed is
only what Ninefold gives them (headers, glue, build flags).

- **gray-brick**: as in the table: its code builds; its resources need
  Apple's later Rez templates.
- **Clapkit** (its library): with Ninefold's headers for `MacWindows.h`,
  `Appearance.h`, `MacTCP.h` and `AppleTalk.h`, and the names Apple's
  later interfaces gave old things (`MenuID`, `ControlPartCode`,
  `MacOpenDriver`...), most of it compiles. What stops it: the copy of
  Apple's resolver glue (`dnr.c`, `AddressXlation.h`) it carries calls
  the resolver through a `ProcPtr`, which the Multiversal Interfaces
  declare as a pointer to an opaque routine descriptor, not as something
  C can call, and expects Mixed Mode's `SIZE_CODE` macros; and its C++
  passes Toolbox types in ways the Multiversal declarations don't allow
  (`const BitMap *` for `BitMap *`, `CharsHandle` for `Handle`), and
  calls `std::remove` without including `<algorithm>`. Those are
  differences between Apple's interfaces and the Multiversal ones, or
  Clapkit's own; the resolver it loads (`'dnrp'` from the MacTCP file)
  isn't in Ninefold either. Not built; not run (see [0.64](#064)).
- **Geomys**: with Ninefold's `MacTCP.h` forced in first, its DNS code
  stops the build: it sends its own DNS queries over MacTCP's UDP
  (`UDPCreate`, `UDPWrite`...). The Multiversal Interfaces don't declare
  UDP's parameter blocks, and Ninefold's MacTCP doesn't have UDP, for
  the reason [MAC68K.md](MAC68K.md#mactcp-055) gives: the sources it is
  written from don't describe them. Its Drag Manager use is behind
  `Gestalt('drag')`, which Ninefold didn't answer then (0.61 does: see
  below).

### 0.61

0.61 filled gaps in Ninefold's own Toolbox rather than porting more
programs: styled TextEdit, `'ppat'` pixel patterns and the Drag Manager
(see [MAC68K.md](MAC68K.md#styled-textedit-pixel-patterns-and-the-drag-manager-061)).

- **ArtfulType**, unchanged, run in the host harness with Markdown typed
  into it: `## Smaller heading` shows as a bold line and `**bold**` as
  bold text inside a line, both from the style runs ArtfulType sets on
  its hidden styled record with `TESetStyle`. Headings aren't bigger
  and italic and code don't show differently: ArtfulType asks for the
  fonts by name (`Times`, `Monaco`), Ninefold has no fonts by those
  names, so `GetFNum` gives the system font, which has one size and no
  italic (0.63 changes that: see [below](#063)). The first line typed
  in the harness is lost before ArtfulType is ready for it; that is the
  harness, not TextEdit.
- **Geomys**: Ninefold now answers `Gestalt('drag')` and has the Drag
  Manager, but Geomys still stops at its build, at MacTCP's UDP (above;
  since 0.64 it builds and browses: [0.64](#064)).
  Its drags go to the Desktop and other programs, which Ninefold's Drag
  Manager does since 0.62 (to the Finder's window and volume icons, not
  the desktop itself).

### 0.63

- **ArtfulType**, unchanged: since 0.63 `GetFNum` finds Ninefold's
  families by the classic names (Times gives Ninefold Serif, Monaco
  Ninefold Mono), and the proportional families have 30 and 36 point
  strikes. Run in the host harness, its body text is in the serif,
  `*italic*` is italic, `` `code` `` is in the monospaced font, and a
  `#` heading (30 points) is bigger than a `##` or `###` one (both 24:
  the Font Manager takes the nearest strike and doesn't scale). See
  [MAC68K.md](MAC68K.md#fonts-by-their-classic-names-063).

### 0.64

- **Clapkit**, unchanged, built again with Retro68 (its README sets up
  Retro68 with Apple's own Universal Interfaces, which Ninefold can't
  include; Ninefold gives it the Multiversal Interfaces and its own
  headers). Ninefold's headers now have the rest of the names it uses
  from Apple's later interfaces: `WindowPartCode`, `suspendResumeMessage`
  and `resumeFlag`, `RegisterAppearanceClient` (it returns `unimpErr`:
  Clapkit calls it only when Gestalt says there is an Appearance
  Manager, and Ninefold says there isn't), Mixed Mode's `SIZE_CODE` and
  `RESULT_SIZE`, `OSTrap` and `ToolTrap` from `OSUtils.h`, and the File
  Manager's calls in Inside Macintosh's form (`PBHGetFInfo(pb, async)`).
  Built with `-fpermissive` (its C++ passes `const BitMap *` and
  `CharsHandle` where the Multiversal declarations take `BitMap *` and
  `Handle`) and `-include algorithm` (it calls `std::remove` without
  including `<algorithm>`), every file compiles but three: its
  networking (`dnr.c`, `ckNetClient.cpp`, `ckNetBaseSocket.cpp`). Those
  stop where the two interfaces differ: Apple's declare `ProcPtr` as a
  function C can call and a MacTCP parameter block's `ioCompletion` as a
  completion routine; the Multiversal ones declare both as a pointer to
  an opaque routine descriptor. That isn't something a header can paper
  over without redefining the Multiversal types, so the library isn't
  built and the example isn't run. (It could, by typing the UPP to match:
  see [0.65](#065), where it builds and connects.)
- Rebuilding ssheven found that Ninefold's headers had
  `kControlIndicatorPart` twice since 0.60 (in `MacTypes.h` and
  `ControlDefinitions.h`), which stopped its build; it is now only in
  `MacTypes.h`, and ssheven builds again. gray-brick is as in 0.60.
- **Geomys**, unchanged, builds and browses. Ninefold's MacTCP now has
  UDP (`UDPCreate`, `UDPRead`, `UDPBfrReturn`, `UDPWrite`,
  `UDPRelease`), and its `MacTCP.h` declares UDP's parameter blocks,
  which the Multiversal Interfaces leave out
  ([MAC68K.md](MAC68K.md#mactcp-055)). With Ninefold's `MacTCP.h`
  forced in first, as in 0.60, two errors were left, both from GCC 14
  being stricter than the compilers Geomys was written with, not from
  anything missing: it puts its own completion routines in a TCP
  parameter block's `ioCompletion`, which the Multiversal Interfaces
  type as a routine descriptor pointer (Clapkit's problem, above; on
  the 68k both are the routine's address), and `gopherplus.c` calls
  `atol` without including `<stdlib.h>`. Built with
  `-Wno-error=incompatible-pointer-types
  -Wno-error=implicit-function-declaration`, so those are warnings as
  they used to be, it links. In the host harness, with its address
  typed (`gopher.test`), it sends its DNS question over UDP to its
  default server, 1.1.1.1 (the made-up network answers DNS at any
  address for programs tried this way, and serves a Gopher menu at
  10.0.0.80:70), connects with TCP and shows the menu: "Done – 4
  items". It has not been tried on a real network: QEMU's Pi has no
  network card.

  ![Geomys showing a Gopher menu in the host harness](media/ninefold-064-geomys.png)

### 0.65

- **Clapkit**, unchanged, builds whole and its example's networking
  works. Its three networking files stopped in 0.64 on two things,
  both now in Ninefold's headers:
  - MacTCP's name resolver. `dnr.c`, Apple's resolver glue, which
    Clapkit carries, loads the resolver's code from a `'dnrp'`
    resource and calls it. Ninefold's System resources now have a
    `'dnrp'` of its own, which hands each call to Ninefold's MacTCP
    driver ([MAC68K.md](MAC68K.md#the-name-resolver-065)).
    `dnr.c` calls that code through a `ProcPtr`, which the Multiversal
    Interfaces declare as a routine descriptor pointer, not a function;
    Ninefold's new `AddressXlation.h` gives the calls (`CallStrToAddrProc`
    and the others) as calls through a C function type, and, for the
    PowerPC, through Mixed Mode.
  - The completion routine's type. Clapkit makes a
    `TCPIOCompletionUPP` and puts it in a parameter block's
    `ioCompletion`, which the Multiversal Interfaces type as a routine
    descriptor pointer. Ninefold's `MacTCP.h` now types the UPP the
    same way (as Apple's interfaces did for the PowerPC), so that
    compiles. On the 68k it is still the routine's address, and for the
    PowerPC `NewTCPIOCompletionUPP` now makes a register-based routine
    descriptor. This also leaves Geomys one flag fewer to build with.

  Built with Ninefold's `MacTCP.h` and `AddressXlation.h` forced in
  first (`-include`, so Clapkit's own copies of Apple's headers add
  nothing), with `-fpermissive` and `-include algorithm` as in 0.64.
  Its kitchen-sink example then runs in the host harness; its
  Networking test was chosen from its Tests menu. It shows the
  machine's address, resolves `google.com` through `dnr.c` and
  Ninefold's resolver, connects, sends its request and shows the first
  line of the answer. The made-up network gives every name the
  address of its own web server for programs tried this way, and that
  server takes a request ended by two bare line feeds, as Clapkit's
  is. As with Geomys, a real network is still to come.

  ![Clapkit's kitchen-sink Networking test in the host harness](media/ninefold-065-clapkit-networking.png)

### On the desktop (QEMU)

Both were then copied onto an SD image (outside the repository) and
opened from the Finder in QEMU:

- **ArtfulType** shows its welcome window (New Document, Open Document),
  opens a new document, and takes typing on several lines; a `#` line
  shows as a heading. Once, in the first of five runs, it quit with
  "passed the Toolbox an address outside its memory" just after a new
  document opened; the next four runs did the same steps without it.
  The message now names the trap, to catch it next time. In 0.63 it was
  looked for again, in 44 runs in QEMU (four at a time, with New
  Document clicked at different moments, typing, clicks in the text and
  menus): 24 on 0.63, 12 on the two kernels of that day, 8 of them on a
  card rebuilt as it was then. It didn't happen again. Not found: it may
  have been something since changed, or it may still be there and
  rarer.
- **BigMaclock** fills the screen with its clock (the time, weekday and
  date, the colon blinking), shows its menu bar on a click, its face on
  H, and quits on Q back to the Finder. It hides the menu bar the way
  68k programs did, by setting `MBarHeight` ($0BAA) to 0. Ninefold had
  been setting that back after every trap and still drew its menu bar
  clock over the program; now a 68k program's `MBarHeight` of 0 hides
  the menu bar, and everything the system draws in it, while that
  program is in front (a host test checks it with Ninefold's own code).

These programs and their builds are not part of `make test`: the
repository holds none of their code, and the tests depend only on it.

## A second set (0.71 read, 0.73 built and run)

Six more open-source programs were fetched to look at, at these commits.
As before, none of their code is in this repository.

| Program | What it is | Licence | Commit |
|---|---|---|---|
| [mill](https://github.com/eric-cgn/mill) | Web browser for 68000 Macs | MIT | f4491ae |
| [aura](https://github.com/matjam/aura) | Web browser; its Mac OS 9 build is PowerPC | MIT | 5c7cf76 |
| [csend](https://github.com/matthewdeaves/csend) | Peer-to-peer chat (MacTCP) | MIT | 778ec2a |
| [mac68Player](https://github.com/magwyz/mac68Player) | Video player | MIT | 4183d4f |
| [cydintosh](https://github.com/likeablob/cydintosh) `mac-app` | Small 68k programs for a Mac Plus emulator on an ESP32 board | MIT | 6353345 |
| [flynn](https://github.com/ecliptik/flynn) | Telnet and Finger client | ISC | 48f3252 |

Step 1, the source search, was done for all six, in the same way as
above. It counts every routine the Multiversal Interfaces give a trap
for, and checks each against Ninefold's trap table. For aura it also
checks the names its PowerPC build imports from InterfaceLib.

| Program | Toolbox calls used | Missing before 0.71 | Missing now |
|---|---|---|---|
| mill | 241 | `SetOutlinePreferred` (`_FontDispatch`), `TEAutoView` | none |
| aura (PowerPC) | 222 | `NewAlias`, `HMGetHelpMenuHandle`, `PlotIconID`, `ReadPartialResource`; `CountMItems` as an InterfaceLib name | none in 0.73; 0.71's "none" was wrong (see below) |
| csend | 92 | `TEAutoView` | none |
| mac68Player | 26 | none | none |
| cydintosh `mac-app` | 63 | none | none |
| flynn | 221 | none | none |

aura was a special case. A PowerPC program does not load at all if it
imports a name InterfaceLib doesn't export. So before 0.71 aura could
not even have started.

What 0.71 added for them (`tools/traps68k.py`, `src/mac68k/compattraps.inc`,
`src/mac68k/moretraps.inc`). Each call is there for 68k programs and,
through the same table, for PowerPC ones:

- `TEAutoView`: accepted. It changes nothing, because Ninefold's TextEdit
  has no auto-scrolling to switch (`TEFeatureFlag` already reports
  every feature off).
- `_FontDispatch`:
  - `IsOutline` is always FALSE, because Ninefold draws bitmap strikes,
    never outlines.
  - `SetOutlinePreferred`/`GetOutlinePreferred` and
    `SetPreserveGlyph`/`GetPreserveGlyph` keep the setting, so a
    program reads back what it set.
  - `FlushFonts` returns noErr.
- `ReadPartialResource`: copies part of a resource, loading it first if
  it isn't loaded. It returns `inputOutOfBounds` for a range outside
  the resource.
- `HMGetHelpMenuHandle`: Ninefold has no Help Manager and no Help menu,
  so it answers NIL and `hmHelpManagerNotInited`.
- `PlotIconID`: draws the family's `ICN#` (or `ICON`) in black and
  white. Alignment and transforms are not applied.
- `NewAlias`, `NewAliasMinimal` and `ResolveAlias`:
  - Only an alias record's first six bytes are public (its userType and
    size). Ninefold keeps the target's FSSpec in the rest.
  - So an alias finds its file as long as the file stays where it was.
    A file that has moved is not searched for.
- InterfaceLib also exports the Menu Manager's older names (`CountMItems`,
  `AddResMenu`, `InsMenuItem`, `DelMenuItem`, `SetItem`, `GetItem`) and
  `CheckMenuItem`, for programs whose headers use them.

A host test (`folder.rsrc` in `tests/host/test_mac68k.c`) checks the
aliases, the outline preference and the Help menu answer.

### Step 2 for the second set (0.73)

All six were built with their own CMake files and the Retro68
toolchains, outside this repository, then run in the host harness
(`NINEFOLD_TRY`, as for the first set) and Aura also on the desktop in
QEMU.

| Program | Built | On Ninefold |
|---|---|---|
| mill | yes | starts, quits with Command-Q |
| aura (PowerPC) | yes | starts, opens a browser window, draws its start page; quits with Command-Q |
| csend | yes | starts and runs (PeerTalk discovery over UDP); quits with Command-Q |
| mac68Player | yes | starts; it quits on Q, its own key, and has no video to play without one |
| flynn | yes | starts, quits with Command-Q |
| cydintosh (CydCtl, Weather, WiFi) | yes | each starts and draws its window; quits with Command-Q. They talk to their ESP32 board through a channel of their own, so on Ninefold they have nothing to show in it |

What building them needed from Ninefold's own headers (`sdk68k/include`,
original, for Retro68's Multiversal Interfaces):

- `static __inline__` in place of `static inline`, for programs built as
  C89 (csend).
- `Lists.h`, with `LLastClick` giving a Cell; the Multiversal Interfaces
  give it as a LONGINT.
- The pre-Carbon accessor macros (`GetWindowPort`, `GetDialogWindow`,
  `GetQDGlobalsThePort`, `GetListDataHandle`...), for programs written
  to the Carbon-era names (csend).
- `VBLProcPtr`, the Sound Manager's rate constants (`rate22khz`,
  `rate11khz`...: Inside Macintosh: Sound gives their values) and
  `kMiddleC`, `TRUE` and `FALSE` (mac68Player).
- Every header includes Ninefold's `MacTypes.h` first, so a program that
  brings its own copy of Apple's `MacTCP.h` (flynn) builds against
  Ninefold's instead of clashing with the Multiversal one.

What running them found, and what was fixed:

- **csend's empty alert.** csend calls `StopAlert(128)` but has no ALRT
  128 of its own. Ninefold's Finder alerts used IDs 128 and up in the
  ROM, so csend got a Finder alert filled with csend's own DITL 128.
  Inside Macintosh: More Macintosh Toolbox (ch. 1) keeps IDs below 128
  for the system; the Finder's alerts and dialogs are now -16300 and up,
  where no program's resources can be.
- **Why csend wanted the alert at all.** PeerTalk, its network layer,
  opens more MacTCP streams than Ninefold allowed a program (16); it now
  allows 64 (`src/mac68k/mactcp.inc`). The TCP/IP stack's own limits are
  unchanged.
- **Aura's missing calls.** 0.71 said Aura imported nothing Ninefold
  lacks. That came from `tools/pefinfo.py`, which compares names with
  Ninefold's tables and got it wrong. The loader itself found 45 missing
  imports when Aura was really run. The loader now lists every missing
  name in the log and says the first in its message
  (`src/ppc/pef.c`), so a later check can't miss them. What 0.73 added
  for them (`tools/traps68k.py`, PowerPC only; 68k programs get these
  from their interfaces' inline traps):
  - Memory and time: `HGetState`, `HSetState`, `GetPtrSize`,
    `SetPtrSize`, `MaxBlock`, `HandleZone`, `SetApplLimit`,
    `GetApplLimit`, `ReadDateTime`, `Microseconds`, `GetDblTime`.
    `HoldMemory` and `UnholdMemory` return noErr: there is no virtual
    memory, so every page is always held. `ReadLocation` reads zeros: Ninefold
    keeps no location or GMT offset.
  - Files: `HOpen`, `HOpenDF`, `HOpenRF`, over `PBHOpen`/`PBHOpenDF`/
    `PBHOpenRF`.
  - TextEdit's scrap: `TEGetScrapLength`, `TEScrapHandle`, `TEFromScrap`,
    `TEToScrap`.
  - The Component Manager: there are no components, so
    `FindNextComponent` and `OpenDefaultComponent` find none and a
    program takes its own path for a missing one (Aura skips Internet
    Config).
  - AppearanceLib's control calls. Ninefold has no Appearance Manager
    and does not answer Gestalt `'appr'`. Calls with a classic Control
    Manager equivalent use it: `ActivateControl`/`DeactivateControl`
    (`HiliteControl`), `SetControlVisibility` (`ShowControl`/
    `HideControl`), `FindControlUnderMouse` (`FindControl`),
    `HandleControlClick` (`TrackControl`). The rest return `unimpErr`,
    as the 68k `Appearance.h` already did. So Aura runs, but its
    Preferences window, which is built from Appearance controls, is
    not expected to work.
  - Open Transport's private entry points (`InitOpenTransportPriv`,
    `CloseOpenTransportPriv`, `OTAsyncOpenEndpointPriv`,
    `OTAsyncOpenInternetServicesPriv`, `OTCloseProviderPriv`). Apple
    never documented them. Aura's own `ot.h` declares their arguments:
    each is the `...InContext` call with the client context last, so
    Ninefold answers them as those calls.
  - Their 68k glue is written word by word, so `test_mac68k` runs each
    call on a running program's processor and compares the result with
    the native Toolbox: memory, time, the TextEdit scrap, `HOpenDF` on
    a file it creates, the control calls on a real button, and the
    Component Manager.
- **Windows of other programs in a program's list.** On the desktop
  (QEMU), Aura crashed at once when a Finder window was open. It walks
  `nextWindow` from `FrontWindow` and takes every window of kind
  `userKind` for one of its own. Ninefold kept one chain of every
  program's windows in the records. As each application had its own
  layer on Mac OS, a window record's `nextWindow` is now the next window
  of the same program. The Window Manager keeps the order of all of them
  apart from the records (`src/toolbox/windows.c`). Low memory's
  `WindowList` is the program's own first window.

Aura draws a page's text with outline fonts: the system's first, then
those in the `Fonts` folder its distribution puts beside it. Ninefold's
fonts are bitmap strikes, so without that folder Aura draws pages
without text. With it on the card beside Aura (Aura's own `build.sh
dist` makes it), Aura found its fonts and drew its start page in QEMU:
the logo, the headings, the search field and button, and the bookmark
tiles. Its large CJK and emoji faces were left out of that card to save
space. Aura's network use (Open Transport and HTTPS) has not been tried
yet.

The first set was checked again on 0.70/0.71 in the host harness:
- ArtfulType, Geomys, Clapkit's example and ssheven start and quit with
  Command-Q.
- BigMaclock runs and quits on Q, its own key.

## Many programs at once: the stress test

`tests/stress/stress.py` runs Ninefold in QEMU and works it the way a
person would, through the serial console's pointer and keys:

1. It opens each bundled program in turn from the Applications folder
   (type its name, then Command-O) until all are running together.
2. It quits them one by one. Each is brought to the front from the
   Application menu, then sent Command-Q.
3. It does this for a number of rounds.

After every round it asks the kernel for its memory figures (the
console's `m`). The figures are the kernel heap, the system zone and
the number of programs still running. It also asks which callers hold
the kernel heap (`M`).

The test fails if any of these happens:
- a program does not start, or does not end;
- a program crashes;
- the kernel stops;
- the kernel heap or the system zone keeps growing after the second
  round (by more than 64 KiB).

When the heap grows, the summary names the code that holds the extra
memory, using `addr2line` on `build/kernel8.elf`.

```
python3 tests/stress/stress.py --rounds 5 --out build/stress
```

It takes about three and a half minutes a round with the 14 (since 0.79, 17) bundled
68k and native programs. That is too long for `make test`, so it is run
on its own.

What it found on its first runs (0.70, 14 programs, 5 rounds, 67
launches, about 17 minutes):
- No crashes, and every program ended when asked.
- The system zone came back to the same size after every round.
- About 8.6 MB of kernel heap stayed in use after the first round. This
  is the 68k translator's code cache, which is made once and kept, so
  it is not a leak.
- The kernel heap then grew by 24 KiB each round. The table of callers
  named `th_of`: each 68k program that used the Thread Manager (Loom,
  among the 14) left its threads' record behind when it quit.
  Open Transport's state had the same fault. Both were freed only for
  PowerPC programs, so a 68k program's open endpoints were also left
  open after it quit. 0.71 frees both for every program.
- Three times, the click on the desktop meant to bring the Finder
  forward landed in Plotter's window. The test then sent Command-O to
  Plotter, and Porter didn't open. This was the test's mistake: it now
  brings the Finder forward from the Application menu.

What it found at 0.79 (17 programs: the 14 above and Jukebox, Mugshot
and Waddlers):
- Only 15 started, whatever the order. Three fixed-size tables in the
  Toolbox ran out: 16 open resource files (the built-in ones, the System
  file and one for each running program), 15 programs in the Process
  Manager, and 48 open files in the File Manager. Mac OS had none of these
  small limits. 0.79 allows 128 resource files, 31 programs and 128 open
  files. When the resource file table was full, the Finder couldn't even
  read the program to see that it was one, so it showed the file's
  description instead of opening it, with no message.
- A program that can't be opened now gets an alert, as on Mac OS, not
  only a line in the window's status bar. When the reason is memory, the
  alert suggests quitting a program first.
- The memory for programs (the system zone, where each one's partition
  lives) is now 96 MB, up from 32 MB. Seventeen programs used about
  19 MB of it, so there is room for more, and for bigger ones.
  (0.82: 192 MB, though memory was not why the 24th program was refused:
  see below.)
- The 24th program open at once was refused with "not enough memory" even
  with most of it free. The Memory Manager's table of zones had 24
  places: the system's zone and 23 programs'. It has 80 now, so the
  limit is the 31 programs the Process Manager allows.
- Ten Mac programs opened, quit and opened again stopped working all at
  once in the second round (0.83, fixed). Two mistakes, both Ninefold's.
  The desktop could go on drawing in a port of a program that had quit;
  choosing a font for its own text wrote eight bytes into the window of
  whichever program had that memory next. And a bad address used while one
  program ran was counted against every program waiting in a call, so all of
  them were stopped for it. Closed windows and freed heaps are now dropped
  from every saved port, and a program answers only for its own mistakes.
- Plotter spends a few seconds drawing before it asks for events, and a
  menu click made during that time is lost, as on Mac OS. The test now
  tries a launch a second time before it calls it a failure.
- Memory still comes back to the same figures after every round: no
  leaks, and no crashes.
