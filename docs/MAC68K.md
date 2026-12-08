# Classic 68k applications (milestone 8b)

Ninefold runs small classic Macintosh applications written for the 68k:
programs whose code is in `'CODE'` resources, the format used from the
first Mac to Mac OS 9. It runs them with its own 68020 interpreter
([M68K.md](M68K.md)) and answers their Toolbox calls with its own
Toolbox ([TOOLBOX.md](TOOLBOX.md)). The Finder launches them like native
applications, and they run alongside them.

![Hello 68k running in QEMU, launched from the Finder](media/ninefold-m8b-hello68k.png)

This is a start, not a complete 68k Mac. Applications that keep to the
parts listed below run; most commercial software uses more (files,
pictures, printing, floating point) and will stop with a message that
says what it was missing. See [Limits](#limits).

## What is whose

| Part | What it is |
|---|---|
| `src/m68k/` | Ninefold's own 68000/68020 interpreter, written from Motorola's manuals (8a). |
| `src/mac68k/dispatch.c` | Ninefold's own A-trap dispatcher, Segment Loader and low memory. |
| `src/toolbox/` | Ninefold's own clean-room Toolbox, written from *Inside Macintosh*. The 68k programs call it. |
| `tools/traps68k.py` | The trap table: trap numbers and Pascal calling conventions, from *Inside Macintosh*. Generates the dispatcher's tables and the SDK's headers and glue. |
| `sdk68k/`, `tools/link68k.py`, `tools/m68kfix.py` | Ninefold's own small SDK for building 68k applications from C with clang. |
| `apps68k/hello/` | Hello 68k, an original sample application. |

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
   below A5 and the jump table) and allocates, in one block in the Mac
   heap: a 64 KB 68k stack, the application's globals below A5, and the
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
   the address, a floating-point instruction, or a trap Ninefold doesn't
   have, by name ("…because it called DrawPicture ($A8F6), which
   Ninefold doesn't have yet").

### What the program is told

| Question | Answer |
|---|---|
| `Gestalt('sysv')` | $0700: the calls of System 7.0 |
| `Gestalt('proc')`, `('cput')` | a 68020 |
| `Gestalt('fpu ')`, `('mmu ')`, `('vm  ')` | none |
| `Gestalt('qd  ')` | $0100: 8-bit Color QuickDraw |
| `Gestalt('addr')` | 32-bit addressing |
| `Gestalt('ram ')`, `('lram')` | the size of the Mac heap's address space |
| anything else | `gestaltUndefSelectorErr` |
| `SysEnvirons` | a Mac II with a 68020 and Color QuickDraw, System 7.0 |
| `ROM85` | $3FFF: a 128K ROM or later with Color QuickDraw |

The 68k code runs in supervisor state, as applications did on a real
68k Mac. The clock (`Time`, `ReadDateTime`) starts at 1 January 2026 at
boot; Ninefold has no real-time clock yet.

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

Two workarounds for the young LLVM back end:

* At `-O2` without `-fpic`, clang 18 emits PC-relative stores to
  globals, which the 68k doesn't have. `tools/m68kfix.py` makes every
  writable internal global external in the IR, and the code is built
  with `-fpic`, so globals go through a table; `crt0` fixes up the
  table's absolute addresses at start.
* Its assembler doesn't accept every 68k mnemonic, so the trap glue in
  `glue.s` is written out as instruction words.

The output is meant to be an ordinary 68k application, but it has only
been run on Ninefold, not on a real Mac or another emulator.

## Tests

`make test` runs `tests/host/test_mac68k.c` on the host, with the
native Toolbox:

* hand-assembled programs (`tests/host/mk_mac68k_tests.py`) for memory
  traps, a call into a second segment through the jump table, `TickCount`,
  `Gestalt`, trap addresses, `NumToString`/`StringToNum`, and `Alert`
  with a 68k filter procedure that chooses the button;
* four that must end with the right message: an illegal instruction, a
  trap Ninefold lacks, a bus error, and the File Manager;
* Hello 68k itself (when clang could build it): its window opens, its
  text is drawn, a scripted click leaves a purple mark, and Command-Q
  quits it.

It also checks that `src/mac68k/traps_gen.inc` matches the trap table.
In QEMU, Hello 68k was opened from the Finder, took clicks, and quit from
its File menu.

## Limits

* **No File Manager** for 68k programs: `_Open`, `_Read`, `PBGetCatInfo`
  and the rest end the application with a message. Neither are Standard
  File, the List Manager, printing, sound or AppleEvents.
* **No floating point**: there is no FPU and no SANE (`Pack4`/`Pack5`).
  Programs built for a 68881 or using SANE stop.
* **No pictures** (`OpenPicture`, `DrawPicture`) and a few other QuickDraw
  calls listed in `KNOWN_MISSING` in `tools/traps68k.py`.
* **One heap.** All applications share the Toolbox's heap zone; there is
  no separate application zone per program, and `SetApplLimit` and
  `MaxApplZone` don't limit anything.
* **No protection.** As on a real Mac, a program can write over the
  Toolbox's data. The Toolbox trusts the handles and pointers a program
  passes. The dispatcher checks that addresses are inside the Mac heap's
  address space, so a wild pointer ends the program rather than the
  system, but it can still damage other programs' data.
* **Far-model segments** (32-bit jump tables) and `'DATA'`-initialised
  globals from other compilers are not loaded. Applications built with
  Retro68 or with MPW/THINK C have not been tried.
* **Speed.** The interpreter decodes every instruction; it is fast
  enough for simple programs, not for games.
* **No real-time clock**, as above.
