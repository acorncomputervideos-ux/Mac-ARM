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
| ArtfulType | 94 | `TEGetHeight`; `TEGetStyle`/`TESetStyle` (styled TextEdit) |
| BigMaclock | 81 | `OpenPort` |
| ssheven | 92 | `FindFolder`, `GetScriptManagerVariable`, `BlockMoveData`; Open Transport for 68k code |
| gray-brick | 134 | the Time Manager (`InsTime`, `PrimeTime`, `RmvTime`), VBL tasks (`VInstall`, `VRemove`), `SndPlayDoubleBuffer`, `GetCIcon`, `Entry2Index` (all there since 0.60) |
| Clapkit | 167 | colour icons (`GetCIcon`, `PlotCIcon`, `DisposeCIcon`), pixel patterns (`NewPixPat`, `MakeRGBPat`, `FillCRect`, `DisposePixPat`), `OpenPort`, `FindFolder`, `TEGetHeight`, `TESetStyle`, `TEAutoView`; `NewRoutineDescriptor` on 68k |
| Geomys | 265 | the Drag Manager, the Notification Manager (`NMInstall`, `NMRemove`), `LaunchApplication`, `FindFolder`, colour icons, `GetAuxWin`, `SetItemIcon` |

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
| ArtfulType | yes | crashed in `SetCursor(GetCursor(watchCursor))`: there were no system cursors, and `SetCursor(NULL)` was not checked; then stopped on `_TEDispatch` once typed into | system cursors `CURS` 1 to 4 (original drawings), `SetCursor(NULL)` ignored, the styled TextEdit calls (`_TEDispatch`) for a monostyled record | runs, takes typing, shows a Markdown heading as a bold line, asks to save on Quit |
| BigMaclock | yes | stopped on `OpenPort` | `OpenPort` and `InitPort` | runs and draws its full-screen start-up picture |
| Geomys | no | | | its `MacTCP.h` clashes with the Retro68 interfaces' declarations (a build problem, not Ninefold's) |
| gray-brick | its code, yes (0.60); its resources, no | | the Time Manager and VBL tasks, `Entry2Index`, `SetPalette` glue; `sdk68k/include` headers for the Apple names it uses (`Patches.h`, `Palettes.h`, `Retrace.h`, `ok`/`cancel`, `KeyMap`, `HGetVol`, `DirCreate`, `TimerUPP`, `true32b`, `initMono`...) | its C code compiles and links unmodified (with `-Wno-error=incompatible-pointer-types`, for its pascal procedures given as `ProcPtr`); its `resources.r` needs Apple's later Rez templates (`ALRT`/`DLOG` by `*_RezTemplateVersion`, `SIZE` with `notDisplayManagerAware`, `'kind'`), which the Multiversal ones don't have and whose layouts Ninefold hasn't a source for; not run |
| Clapkit | no | | | its CMake files did not configure (no make program set): a build-setup problem |
| ssheven | yes, unmodified, with `compat/ssheven/build.sh` (0.59) | after 0.58: no Open Transport headers or libraries to build with; then `Gestalt('otan')` unanswered, a synchronous non-blocking `OTConnect` returning at once, a lost redraw behind a dialog | the Thread Manager for 68k code, `FindFolder`, `sdk68k/include` headers and glue, `Gestalt('otan')`/`('otvr')`, `OTConnect`, `ModalDialog` updates | logs in to an SSH server and works as a terminal ([below](#ssheven-059)) |

What the TextEdit calls do: Ninefold's TextEdit keeps one font, style
and size for a whole record, as a record made by `TENew` does on a real
Mac. `_TEDispatch` does what *Inside Macintosh: Text* says each call
does with such a record: `TEGetStyle` and `TEContinuousStyle` report the
record's font, style and size, `TEGetHeight` adds up line heights,
`TESetStyle` and `TEReplaceStyle` change nothing, and styled text is
inserted as plain text. So ArtfulType edits, but the styling it asks for
inside a line does not show yet.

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
- Its **Preferences** dialog uses pop-up menu controls (`popupMenuProc`,
  procID 1008), which Ninefold doesn't have yet.
- Key authentication, and anything on the Pi itself: QEMU's Pi has no
  network card, so ssheven has run only in the host harness.

The harness's typing (`NINEFOLD_TRY_TYPE`) grew for this: `_` waits a
little, `~` longer, `{x,y}` clicks there, and `@` saves the screen as
`try-NAME-1`, `-2`...; the whole script is given at once, since a
program in a modal dialog's loop doesn't come back to the harness
between steps. With `NINEFOLD_TRY_ONLY` the card image is mounted, so
programs have a System Folder; `kill -USR1` saves the screen of a
program that seems stuck and lists its last calls.

### On the desktop (QEMU)

Both were then copied onto an SD image (outside the repository) and
opened from the Finder in QEMU:

- **ArtfulType** shows its welcome window (New Document, Open Document),
  opens a new document, and takes typing on several lines; a `#` line
  shows as a heading. Once, in the first of five runs, it quit with
  "passed the Toolbox an address outside its memory" just after a new
  document opened; the next four runs did the same steps without it.
  Not found yet. The message now names the trap, to catch it next time.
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
