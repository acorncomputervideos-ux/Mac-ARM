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
| gray-brick | 134 | the Time Manager (`InsTime`, `PrimeTime`, `RmvTime`), VBL tasks (`VInstall`, `VRemove`), `SndPlayDoubleBuffer`, `GetCIcon`, `Entry2Index` |
| Clapkit | 167 | colour icons (`GetCIcon`, `PlotCIcon`, `DisposeCIcon`), pixel patterns (`NewPixPat`, `MakeRGBPat`, `FillCRect`, `DisposePixPat`), `OpenPort`, `FindFolder`, `TEGetHeight`, `TESetStyle`, `TEAutoView`; `NewRoutineDescriptor` on 68k |
| Geomys | 265 | the Drag Manager, the Notification Manager (`NMInstall`, `NMRemove`), `LaunchApplication`, `FindFolder`, colour icons, `GetAuxWin`, `SetItemIcon` |

Calls that turned up in this search but that Ninefold does handle under
another name or as glue (`CountMItems`, `NewPtrClear`, the `PB...Sync`
forms, the Apple Event Manager's) are left out.

The calls that come up most often are `FindFolder` (in three programs),
colour icons (three) and `OpenPort` and `TEGetHeight` (two each).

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
| gray-brick | no | | | needs `Patches.h` and the `ok`/`cancel` constants, which the Multiversal Interfaces lack |
| Clapkit | no | | | its CMake files did not configure (no make program set): a build-setup problem |
| ssheven | not tried | | | needs Open Transport for 68k code, which Ninefold doesn't have yet |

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

These programs and their builds are not part of `make test`: the
repository holds none of their code, and the tests depend only on it.
