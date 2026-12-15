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

Not done yet. These programs' build files (CMake) run as part of a
build, so building code fetched from elsewhere waits for the owner's
go-ahead. When they are built, each will be run in the host harness
(`tests/host/test_mac68k.c`) and in QEMU, and the first call or
behaviour each one fails on will be fixed.
