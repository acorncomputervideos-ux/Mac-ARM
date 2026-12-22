# PowerPC applications (milestones 9a, 9b, 9c and 10)

Milestone 9 runs classic PowerPC applications. Milestone 9a is the
processor: an interpreter for the 32-bit PowerPC instructions an
application runs in user state, in `src/ppc/`; milestone 9b adds its
floating point. Milestone 9c loads and runs PowerPC applications on it:
a loader for PEF code fragments, a small Code Fragment Manager, an
InterfaceLib that reaches Ninefold's Toolbox, and a Mixed Mode for
callbacks (see [below](#running-powerpc-applications-milestone-9c)).
Three of the Retro68 sample programs run as PowerPC applications, in
the host test and on the card.

![The PowerPC build of Almanac in Ninefold](media/ninefold-m9c-ppc.png)

## What it is, and where it comes from

| | |
|---|---|
| `src/ppc/ppc.h`, `src/ppc/ppc.c` | the interpreter: original code, written for Ninefold |
| `src/ppc/fpu.inc` | the floating-point unit: IEEE arithmetic in integers, and the FPSCR (original code) |
| `src/ppc/selftest.c` | a few instructions run at boot, to check the kernel build (`ppc: interpreter self-test ok` in the serial log) |
| `tests/host/test_ppc.c` | the host test: hand-written cases, then the reference vectors |
| `tools/ppc_oracle.py` | makes the reference vectors with Unicorn (a development tool only) |

It is written from the published architecture books: *PowerPC
Microprocessor Family: The Programming Environments for 32-Bit
Microprocessors* (IBM and Motorola) and the PowerPC 750 user's manual. No
code comes from Apple, from QEMU or from any other emulator. It is an
interpreter, not an emulator of a Macintosh: there is no Mac ROM, no
Mac OS and no supervisor state. Ninefold itself plays the part of the
operating system, as it does for 68k applications.

## What it runs

The model is a PowerPC 750 (the G3) in user state:

* integer arithmetic, with the `o` forms (XER's OV and SO) and the `.`
  forms (CR0), the carrying forms (XER's CA), multiply and divide;
* logical instructions, rotates (`rlwinm`, `rlwimi`, `rlwnm`) and shifts,
  `cntlzw`, `extsb`, `extsh`;
* compares, traps (`tw`, `twi`), the condition register (`mcrf`,
  `crand` and the rest, `mfcr`, `mtcrf`, `mcrxr`);
* branches (`b`, `bc`, `bclr`, `bcctr`, with the CTR decrement and the
  link register);
* loads and stores of bytes, halfwords and words, with update, indexed,
  byte-reversed (`lwbrx` ...), multiple (`lmw`, `stmw`) and string
  (`lswi`, `lswx`, `stswi`, `stswx`); misaligned addresses work, as on a
  750;
* `lwarx` and `stwcx.` (one reservation; they take the alignment
  exception off a word boundary);
* `mfspr` and `mtspr` for XER, LR and CTR, and `mftb` (the time base
  counts instructions unless Ninefold gives it a clock);
* `dcbz` (a 32-byte block), and the cache and ordering instructions that
  do nothing for a program (`dcbf`, `dcbst`, `dcbt`, `dcbtst`, `icbi`,
  `sync`, `isync`, `eieio`);
* floating point (milestone 9b), below.

An exception stops the instruction and is handed back to the caller
(`ppc_step` returns it, `cpu->ex` holds SRR0, SRR1's reason bits and the
faulting address): a trap, an illegal or supervisor-only instruction (a
program exception), `sc`, a load, store or fetch the memory callbacks
refuse (DSI, ISI), and the alignment exception.

There is **no AltiVec**, as on a 750: its instructions are illegal. Nor
is there anything supervisor-only, an MMU, interrupts or the 601's
POWER instructions.

## Floating point (milestone 9b)

The 750's floating-point instructions, all of them:

* arithmetic in double and single precision: `fadd`, `fsub`, `fmul`,
  `fdiv`, and the multiply-adds `fmadd`, `fmsub`, `fnmadd`, `fnmsub`
  (one rounding of the exact `a × c ± b`), each with its `s` form;
* `frsp`, `fctiw`, `fctiwz`, `fcmpu`, `fcmpo`, `fsel`, `fmr`, `fneg`,
  `fabs`, `fnabs`, and the estimates `fres` and `frsqrte`;
* loads and stores of singles and doubles in every form, and `stfiwx`;
  `lfs` widens a single exactly, `stfs` narrows by the architecture's
  bit mapping;
* the FPSCR: `mffs`, `mtfsf`, `mtfsfi`, `mtfsb0`, `mtfsb1`, `mcrfs`,
  and the `.` forms that copy its top four bits to CR1.

The arithmetic is IEEE 754, written with integers (`__int128` for the
exact products of the multiply-adds), because Ninefold's kernel is
built without floating-point registers. That means it is the same on
the host and on the Pi. It covers all four rounding modes,
denormals (tininess is detected before rounding), NaNs (a signalling NaN
made quiet; with several NaN operands, the first of A, B, C), and every
FPSCR bit the architecture defines:
* the sticky exception bits and their summaries;
* FX, set only when an exception bit goes from 0 to 1;
* FR and FI, which say how the last result was rounded;
* the result class (FPRF, for single-precision results in single
  format);
* the enable bits. An enabled invalid operation or zero divide leaves
  the target register alone, and enabled overflow and underflow give
  the exponent-adjusted result.

Floating-point exceptions never trap. Mac OS runs programs with
MSR[FE0,FE1] clear, so FEX is only a flag.

`fsqrt` and `fsqrts` are illegal, as on a 750. The estimates aren't the
750's own tables, which aren't published. They are the IEEE
reciprocal and reciprocal square root, which is within what the
architecture allows: `fres` rounds a double 1/x to single, and `frsqrte`
rounds a square root and then its reciprocal, as QEMU does, which makes
them checkable.

## How it is checked

Most of the test is a comparison with an independent implementation:
[Unicorn](https://www.unicorn-engine.org/), a library build of QEMU's CPU
models. `tools/ppc_oracle.py` makes random instruction words for each of
the about 190 instructions in its table (each instruction's own fields
random, its reserved bits clear) and random register states (half the
registers pointing into the test memory, so that loads and stores
happen; floating-point values drawn from the cases that matter: zeros,
denormals, infinities, quiet and signalling NaNs, numbers near overflow
and underflow, single-precision values, small integers; the FPSCR's
rounding mode, enables and sticky bits at random), runs each one in
Unicorn as a 750 in user state, and records every register after, the
bytes stored, or the exception taken.
`tests/host/test_ppc.c` replays every record through Ninefold's
interpreter and compares. With the default 300 states per instruction
that is 58,200 records (44,528 replayed, the rest skipped or
undefined), made in about a minute and replayed in a fraction of a
second.

Records are left out (counted as skipped) when the instruction reaches
outside the test memory, and when the architecture calls the form
invalid or the result undefined: a load with update into its own base
register, `lmw` or `lswi` over their base register, a divide by zero or
of the most negative number by −1, `mulhw` with OE set, `bcctr` that
would decrement CTR. Ninefold does something definite in each of these
(a 750 does something too), but it has no reference to agree with.

Unicorn needed some handling, all in the oracle script:

* its XER register reads and writes leave out SO, OV and CA, which QEMU
  keeps apart, so the script sets XER with an `mtxer` and reads it with
  an `mfxer`;
* its write hook doesn't see the stores of `stmw`, the string stores
  and `dcbz`, so for those the script compares the whole memory;
* it keeps translated code after the memory under it changes, so the
  script drops the cache for the instruction each time;
* one Unicorn that has run many thousands of records can crash, so the
  script starts a new one every thousand records.

Where QEMU and the 750 manual differ, Ninefold follows the manual, and
the oracle leaves those records out or doesn't compare the bits concerned
(each record carries a mask). The hand-written tests check Ninefold's
behaviour in these cases:

* QEMU takes the alignment exception for a misaligned `stwcx.` only
  when the store would happen.
* FPSCR[FR] isn't computed by QEMU at all.
* QEMU sets FX whenever an exception recurs, and the architecture only
  when an exception bit goes from 0 to 1.
* QEMU takes a floating-point program exception for an enabled
  exception even with MSR[FE0,FE1] clear.
* With VE or ZE enabled, QEMU writes the target of an invalid
  operation or zero divide.
* QEMU rounds single-precision arithmetic to 24 bits but with the double
  exponent range, so it never makes a single-precision denormal nor
  reports its underflow. It also classes single-precision results as
  doubles in FPRF (`frsp` too).
* With UE enabled, QEMU raises underflow only for an inexact tiny
  result.
* `fnmadd` and `fnmsub` in the directed rounding modes: QEMU negates
  before rounding, and the 750 manual defines them as `fmadd`/`fmsub`
  and then negate.
* `fctiw` of a large positive number gives 0x80000000 in QEMU,
  0x7FFFFFFF in the architecture; the high word of `fctiw`'s result
  and FPRF are undefined.
* `fcmpu`/`fcmpo` clear FI in QEMU, and `fcmpo` sets FPRF's C bit; the
  architecture changes neither. QEMU clears FI after `mtfsb0`/`mtfsb1`,
  won't set FI with `mtfsf`/`mtfsfi`, and won't set NI with `mtfsb1`.
* `fres`/`frsqrte` of zero raise no zero divide in QEMU.
* For infinity × zero (or × a NaN) + infinity in a multiply-add, QEMU
  raises VXISI as well. The product isn't an infinity, and the books
  don't settle it.

`mtxer` keeps XER's reserved bits as QEMU does (apart from two of
POWER9's), which no program can tell from the 750.

To run it, install Unicorn for the Python that `make test` uses (the
same as for the 68k interpreter, see [M68K.md](M68K.md)):

    python3 -m venv ~/ninefold-venv && ~/ninefold-venv/bin/pip install unicorn
    make test M68K_PYTHON=~/ninefold-venv/bin/python
    make test M68K_PYTHON=~/ninefold-venv/bin/python PPC_STATES=2000   # more cases

Checked with Unicorn 2.1.4 (2.1.0's `ctl_flush_tb`, which the 68k
oracle uses, is broken; the PPC oracle works on either).

Without Unicorn, `make test` runs the hand-written cases only and says
so.

Results at the time of writing (milestone 9b): no differences in the
hand-written cases, nor in any replayed record at 300 states per
instruction (44,528 records) or at 1000 (147,961).

## Running PowerPC applications (milestone 9c)

Everything here is original code, written for Ninefold from the
published descriptions: *Inside Macintosh: PowerPC System Software*
(the PEF container, the loader section, the relocation and pattern-data
opcodes, routine descriptors and procInfo) and *Mac OS Runtime
Architectures*. No Apple code is in it, and no Apple library is loaded:
"InterfaceLib" is Ninefold's own clean-room stand-in, under the name
PowerPC applications import. It is not an emulation of a Power
Macintosh either: there is no Mac ROM, no nanokernel and no 68k
emulator from Apple. Ninefold's own 68k interpreter and Toolbox do that
work.

| | |
|---|---|
| `src/ppc/pef.h`, `src/ppc/pef.c` | the PEF loader: sections, pattern data, imports, relocations, exports |
| `src/mac68k/powerpc.inc` | running a fragment: InterfaceLib, Mixed Mode, the process (part of the 68k dispatcher) |
| `src/mac68k/ppcglue_gen.inc` | InterfaceLib's routines, made by `tools/traps68k.py ppc` |
| `tests/host/test_pef.c` | the loader's host test |
| `tools/pefinfo.py` | lists a fragment's sections, entry points, imports and exports |

### What makes an application a PowerPC one

A `'cfrg'` resource (ID 0) with a member for the `'pwpc'` architecture,
used as an application, whose code is in the data fork. Ninefold reads
the member's offset and length (0 meaning to the end of the fork) and
its stack size (256 KB when it says none; at least 64 KB, at most 4 MB).
A file with both a `'cfrg'` and `'CODE'` resources (a "fat"
application) runs its 68k code for now, which Ninefold has run longer;
a Power Macintosh would choose the PowerPC code.

### The loader

`pef_load()` checks the container header (`Joy!` `peff` `pwpc`,
version 1) and every section header, then makes each instantiated
section in the application's heap: code and constant sections copied,
data sections copied or unpacked from pattern data (all five opcodes:
zero, block copy, repeated block, and the two interleaved forms), the
rest of each section zeroed. The loader section gives the imported
libraries and symbols, the relocations, and the main, init and term
entry points; a copy of it stays for the exports, which
`pef_find_export()` looks up in its hash table.

Each imported symbol is resolved by the caller (for an application,
InterfaceLib, below). A weak symbol, or any symbol of a weak library,
that isn't there becomes 0, as on Mac OS; a strong one that isn't there
stops the launch with a message that names it and its library ("it
needs `DragWindow` (from InterfaceLib), which Ninefold doesn't have").

Every relocation opcode in the book is done: `BySectDWithSkip`, the run
group (`BySectC`, `BySectD`, `TVector12`, `TVector8`, `VTable8`,
`ImportRun`), the small-index group (`SmByImport`, `SmSetSectC`,
`SmSetSectD`, `SmBySection`), `IncrPosition`, `SmRepeat`,
`SetPosition`, `LgByImport`, `LgRepeat` and `LgSetOrBySection`. Every
offset, count and index is checked against the section and the tables
before it is used, so a broken or hostile file is refused rather than
writing outside its sections.

### InterfaceLib

Each symbol an application imports from InterfaceLib becomes a
transition vector in the system heap whose code address is a
`sc` instruction Ninefold keeps at a fixed address, and whose second
word is the routine's number. When the application calls it, the
interpreter stops at the `sc`, and Ninefold looks at r2 to see which
routine it was.

Most routines (690 at present) are run through the 68k Toolbox Ninefold
already has: `tools/traps68k.py` holds, for every Toolbox call the 68k
SDK knows, the 68k glue that pushes its arguments and makes the trap
(or the selector and trap of a package or dispatcher). `traps68k.py ppc`
writes the same glue as data for the PowerPC side. A call copies the
arguments from r3-r10 and the stack (the PowerPC calling convention)
into a C-convention 68k frame, runs the glue on the application's 68k
processor, and returns D0 in r3. The Toolbox code a 68k application
calls and a PowerPC application calls is therefore the same code, and
is tested by both.

A few routines are native to Ninefold instead, because on a Power
Macintosh they have no 68k trap (or their 68k form passes registers the
glue can't give): `NewRoutineDescriptor`, `DisposeRoutineDescriptor`,
`CallUniversalProc`, `BlockMoveData`, and the high-level File Manager
calls (`FSOpen`, `OpenRF`, `FSClose`, `FSRead`, `FSWrite`, `GetFPos`,
`SetFPos`, `GetEOF`, `SetEOF`, `Create`, `FSDelete`, `GetVRefNum`,
`FlushVol`, `GetVol`, `SetVol`), which Retro68's C library uses. The
file calls build a parameter block and go to the same File Manager as
68k programs.

`tools/pefinfo.py --missing App.pef` lists what an application imports
that Ninefold's InterfaceLib doesn't have, before it is tried.

### Low memory

The system globals keep their 68k addresses on a Power Macintosh, and
PowerPC code reaches them two ways. It can read and write them directly
(guest memory starts at 0 for the PowerPC as for the 68k, so this always
worked), or it can call the accessor functions of Universal Interfaces'
`LowMem.h`, which InterfaceLib exports: `LMGetTicks`, `LMGetCurApName`,
`LMSetApplScratch` and the rest, 391 of them for 196 globals. Programs
built with Apple's or Metrowerks' tools call the functions; Retro68's
headers make them inline reads.

Ninefold has all 391 (`src/mac68k/lowmem.inc`, with the table made by
`tools/lowmem.py`). They read and write low memory (one for the whole system, as on a
Mac), as a 68k program's own reads and writes do. Before each get, Ninefold fills
in the globals it keeps up to date (`Ticks`, `Time`, `CurApName`,
`CurApRefNum`, `CurrentA5`, `CurStackBase`, the zones, `MBarHeight`,
`WindowList`, `MemErr`, `ResErr`, `CurMap`, the mouse's location and
button, and the rest of `mac68k_sync`). Two sets reach the Toolbox
itself: `LMSetTheZone` changes the current zone and `LMSetResLoad` the
Resource Manager's flag. Each kind of global is passed the way
`LowMem.h` declares it:

* values of 1, 2 or 4 bytes as themselves;
* `Point`s returned through a pointer in r3, as every structure result is
  on the PowerPC, and set by value;
* `Rect`s, `Pattern`s, `RGBColor`s and the `Cursor` through a pointer,
  both ways;
* strings (`CurApName`, `FinderName`, `SysResName`) and byte arrays and
  queue headers (`ApplScratch`, `ToolScratch`, `EventQueue`) got as
  their address, set by copying (a string cut to fit);
* the tables `DAStrings`, `Lvl2DT` and `ExtStsDT` by index.

The names, and which globals have a get or a set, are InterfaceLib's
exports as Retro68's import library lists them. The addresses and types
are Inside Macintosh's, checked against the multiversal definitions
Retro68 uses where they have the global (176 of the 196). There they
disagree once: multiversal puts `MouseLocation` at $82C, which Inside
Macintosh gives as `RawMouse`, with `Mouse` at $830; Ninefold follows
Inside Macintosh. Globals Ninefold doesn't keep (the serial ports, the
SCSI and sound hardware, the journaling hooks) read as whatever a
program last wrote there, 0 at first.

InterfaceLib exports almost no data as such: in Retro68's list its one
data symbol is `CallComponentUPP`, which Ninefold doesn't have (the
Component Manager isn't there). `qd` lives in the application, as on
Mac OS.

Tally's sixth line calls eight of the accessors (`lowmem.c`, which
declares them itself, away from Retro68's inline ones) and checks each
against a direct read of the same address: `Ticks`, `CurApName`,
`ApplScratch` set and read back, `DAStrings` by index, `MBarHeight`,
and `MouseLocation`'s structure result.

### The Thread Manager

PowerPC applications get cooperative threads from ThreadsLib, as on a
Power Macintosh (`src/mac68k/threads.inc`, original code written from
Inside Macintosh: Thread Manager). All 22 of its calls are there:
`NewThread`, `DisposeThread`, `YieldToAnyThread`, `YieldToThread`,
`GetCurrentThread`, `GetThreadState`, `SetThreadState`,
`SetThreadStateEndCritical`, `ThreadBeginCritical`, `ThreadEndCritical`,
`SetThreadScheduler`, `SetThreadSwitcher`, `SetThreadTerminator`,
`CreateThreadPool`, `GetFreeThreadCount`, `GetSpecificFreeThreadCount`,
`GetDefaultThreadStackSize`, `ThreadCurrentStackSpace`,
`GetThreadCurrentTaskRef`, `GetThreadStateGivenTaskRef`,
`SetThreadReadyGivenTaskRef` and `SetDebuggerNotificationProcs`.
`Gestalt('thds')` says the Thread Manager is there, to PowerPC
applications only.

How it works:

* Each thread has its own PowerPC registers, floating-point ones
  included, and its own stack, taken from the application's heap (64K
  unless it asks for another size, and at least 8K). The application's
  main routine runs on the application's own thread,
  `kApplicationThreadID`.
* A thread runs until it yields, changes a thread's state, disposes of
  itself or returns from its entry routine. Ninefold then saves its
  registers and loads the next one's. The next one is the one suggested,
  if it is ready; then the scheduler's choice, if the application set
  one; then the next ready thread in turn.
* A thread that returns from its entry routine ends. Its result goes
  where `NewThread` was told, and its terminator runs.
* Switchers run as their thread leaves and as it comes back.
* `CreateThreadPool` keeps a count of premade threads for
  `kUsePremadeThread`. A thread disposed of with `recycle` goes back to
  the pool.
* Errors are the documented ones: `threadTooManyReqsErr` (-617),
  `threadNotFoundErr` (-618) and `threadProtocolErr` (-619).

Limits:

* **Preemptive threads**: `kPreemptiveThread` is refused with
  `paramErr`. The Thread Manager never offered them to PowerPC code.
* **No switch inside a callback.** A thread changes only in a call the
  application makes at its top level. When the Toolbox, StdCLib or the
  Thread Manager itself has called the application back, the callback
  runs on the stack of the call that made it. There, a yield does nothing
  and returns `noErr`, and stopping the current thread returns
  `threadProtocolErr`.
* **At most 32 threads**, the application's own included.
* **68k applications** have the same calls since 0.59, but not through
  their trap: `_ThreadDispatch` ($ABF2) takes selectors Ninefold can't
  check against a published source, so it isn't there. A 68k program
  built from source links Ninefold's own glue instead
  (`sdk68k/threadsglue68k.c`), which reaches the same code by name
  ([MAC68K.md](MAC68K.md#threads-findfolder-colour-icons-and-ssheven-059)).
* Threads end with the application. Their terminators don't run when it
  quits.

Tally's seventh line uses 12 of the calls (`threads.c`, which declares
them itself: Retro68 has no `Threads.h`):
* two threads take turns with the application's own thread, each adding
  to a string and keeping a floating-point value in a register across its
  yields;
* a third starts suspended, is woken, and disposes of itself with a
  result;
* the pool, the terminators, a switcher and the stack space are checked
  along the way, and so is a `qsort` comparison called back on a
  thread's own stack.

### Mixed Mode: callbacks into PowerPC code

The Toolbox calls application code back: event handlers, list and
control actions, filters. A PowerPC application hands it a routine
descriptor (a UPP) made by `NewRoutineDescriptor`: 32 bytes starting
with the 68k instruction `_MixedModeMagic` ($AAFE), then the procInfo
(the calling convention, and the size of the result and of each
argument), the ISA and the routine. When 68k code (the Toolbox, through
the dispatcher) jumps to a descriptor, the $AAFE trap takes the
arguments off the 68k stack by the procInfo (Pascal or C convention),
calls the PowerPC routine on the application's PowerPC stack, and puts
the result back as the 68k caller expects. Callbacks nest (a callback
that calls the Toolbox that calls back again) up to eight deep.
`CallUniversalProc` does the other direction for a descriptor of 68k
code, and calls a PowerPC routine directly.

**Register-based routines (0.56).** Some routines take their parameters
in 68k registers, not on the stack: I/O completion routines (the
parameter block in A0), and hooks and definition procedures of some
kinds. Their procInfo says so (`kRegisterBased`, 2). It is laid out as
Inside Macintosh: PowerPC System Software gives it:
* bits 0-3 hold the convention;
* bits 4-5 the result's size, and bits 6-10 the result's place;
* from bit 11, each parameter in 5 bits, its size in 2 and its register
  in 3, up to four of them.

Registers are numbered as the Multiversal Interfaces' `kRegisterD0`...:
D0-D3 are 0-3, A0-A3 4-7, D4-D7 8-11 and A4-A6 12-14. A result may also
go to one of the CCR's C, V, Z, N or X bits (16-20), which a Boolean
sets. Called from 68k code, the $AAFE trap reads the parameters from
the registers and calls the PowerPC routine. It keeps every 68k register
as it was, but for the result. `CallUniversalProc` with such a procInfo
on 68k code loads the registers, runs the code and reads the result
back.

The Multiversal Interfaces give no register-based procInfos, so a
Retro68 program writes the number itself: Relay's completion routine is
`NewRoutineDescriptor(proc, 0x9802, kPowerPCISA)`, one 4-byte parameter
in A0. The host test runs Relay built for the PowerPC. MacTCP calls that
completion routine for each asynchronous call, and the routine checks
that it got the parameter block with its result already set. The
other direction (`CallUniversalProc` on 68k code with a register-based
procInfo) is written but not yet run by a test. Neither the bit layout
nor the register numbers above have been checked against Apple's own
`MixedMode.h`. The dispatched conventions (`kD0DispatchedPascalStackBased` and
the rest) and `kSpecialCase` are still refused with a message.

One deliberate difference: `NewRoutineDescriptor` gives back the
descriptor it already made for the same routine, procInfo and ISA,
where Mac OS made a new one each time. Programs compare UPPs (Courier
checks that `AEGetEventHandler` gives back the handler it installed,
against a second `NewAEEventHandlerUPP(open_app)`), and a UPP made in a
loop and never disposed of then costs nothing. `DisposeRoutineDescriptor`
leaves such a shared descriptor in place.

### The process

A PowerPC application is a process like a 68k one, and shares its
plumbing: an application heap of its own (sized from its `'SIZE'`
resource and its sections), a small 68k world for the glue and the
Toolbox's callbacks, the resource fork open, the Apple event queue, the
Application menu. Its PowerPC stack is in its heap. The init routine,
if the fragment has one, runs first with a `CFragInitBlock`; then the
main entry point (`__start` for Retro68), with LR pointing at a second
`sc` that ends the process (as `ExitToShell`) if `main` returns.

A crash ends the application only, as for a 68k one, with a message
saying what happened: an illegal instruction, a trap, a load or store
outside the application's memory, a jump into it, or a misaligned
`lwarx`/`stwcx.`.

### What doesn't work yet

* **Shared libraries** came in 9f (below). Libraries Ninefold has no
  stand-in for (QuickTime and the rest; Open Transport since 0.54) are
  refused unless the application imports them weakly.
* **Low memory** came later (0.51.1): see [Low memory](#low-memory).
* **Register-based callbacks** came in 0.56
  ([above](#mixed-mode-callbacks-into-powerpc-code)). The dispatched and
  special-case conventions are not supported, nor are
  `CallUniversalProc`s with more than 13 arguments.
* **Fat applications** run their 68k code (above).
* **Speed.** The interpreter runs each instruction in C. The PowerPC
  Almanac's start (about 60,000 PowerPC instructions and 1,900 Toolbox
  calls) is instant, but heavy computation is slow; milestone 10 is a
  translator.

### Building PowerPC applications

The samples build with Retro68 configured for PowerPC (its
`build-toolchain.bash --no-68k --no-carbon` gives one alongside or
instead of the 68k toolchain), named by `RETRO68PPC`:

    make RETRO68=~/Retro68-build/toolchain RETRO68PPC=~/Retro68-ppc/toolchain test

Each becomes `build/appsppc/Name` (the PEF container, the data fork)
and `build/appsppc/._Name` (its resources and Finder info), and goes on
the card in `Applications/Test Programs/PowerPC/`. `make test` runs each again in the
68k host test as a PowerPC application, with the same checks
(Telegraph's Apple events to and from another PowerPC process
included).

Almanac, Courier and Telegraph build for both processors. The other
four samples are 68k programs at the source level, not because of a
limit in Ninefold: Plotter is built with `-m68020 -m68881`, Gazette has
68k inline assembly, Interest calls the 68k SANE packages directly, and
Swatches uses `HiWord`/`LoWord`, which the PowerPC interfaces leave to
the program.

### How the loader is checked

`tests/host/test_pef.c` builds containers by hand: one for each
relocation opcode and each pattern-data opcode, with the values worked
out from the book, exports through the hash table, weak and strong
imports that aren't there, a relocation outside its section, files cut
short, and 4,000 randomly damaged containers, all under AddressSanitizer
and UndefinedBehaviorSanitizer, with the heap checked for leaks after
each. The whole path (loading, InterfaceLib, Mixed Mode, the process)
is checked by running the Retro68 samples in `test_mac68k`.

## Shared libraries (milestone 9f)

![Abacus, a PowerPC application with a shared library of its own](media/ninefold-m9f-abacus.png)

Ninefold's Code Fragment Manager loads shared libraries as well as
applications: PEF fragments of their own, and a set of built-in ones.
As in 9c, all of it is original code written from *Inside Macintosh:
PowerPC System Software* and *Mac OS Runtime Architectures*; no Apple
library is loaded or included.

| | |
|---|---|
| `src/mac68k/cfm.inc` | the Code Fragment Manager: finding, loading, versions, init routines, the calls below |
| `src/ppc/mathlib.h`, `src/ppc/mathlib.c` | MathLib, a clean-room stand-in, on Ninefold's SANE arithmetic |
| `src/toolbox/process.c` | where a library is looked for on the card |
| `apps68k/retro68/abacus` | Abacus and AbacusLib, the sample |
| `tests/host/test_mathlib.c` | MathLib against the host's C library |
| `tools/pefentry.py` | names a library's init and term routines, which Retro68's MakePEF leaves out |

### Finding a library

An imported library is first matched, by name and without regard to
case, against Ninefold's own libraries:

| Library | What it exports |
|---|---|
| `InterfaceLib` | the Toolbox (9c), the low-memory accessors, and the Code Fragment Manager calls |
| `CFragManager` | the Code Fragment Manager calls |
| `MathLib` | the floating-point functions below |
| `StdCLib` | the C library ([StdCLib](#stdclib)) |
| `ThreadsLib` | the Thread Manager ([The Thread Manager](#the-thread-manager)) |
| `AppearanceLib`, `ControlsLib`, `DialogsLib`, `MenusLib`, `WindowsLib`, `FontManager`, `QuickDrawText` | the same Toolbox routines as InterfaceLib, for programs linked against the split Mac OS 8 and 9 libraries |

Anything else is a library of the program's own, looked for, as Mac OS
did, in this order: a `'cfrg'` member of the application's own file,
then the files of type `'shlb'` in the application's folder, then those
in `ninefold/Extensions` on the card. A file is a match when its
`'cfrg'` has a library member for the PowerPC (`usage` 0) with that
name; its data fork, from the member's offset and length, is the PEF
container. The file's name does not matter.

A library that imports others has them loaded first, depth first, so
each is ready before anything that uses it; one that imports itself
through others is refused rather than looping. Versions are checked as
the book says: a library's current version must be at least the
importer's oldest acceptable one, and the library's oldest definition
no newer than the version the importer was linked against (0 meaning
none was given). A missing or unacceptable library stops the launch,
naming it ("it needs the shared library "AbacusLib", which isn't beside
it or in ninefold/Extensions"), unless it was imported weakly, in which
case its symbols are 0. Each library's init routine runs, with its
`CFragInitBlock` (connection, locator and name), after the libraries it
needs and before the application's own; a failing one stops the
launch.

Each application has its own copy of each library (its data sections
included), as with Mac OS's default "per context" sharing: two
applications using AbacusLib don't see each other's data.

### The calls

`GetSharedLibrary`, `GetDiskFragment`, `GetMemFragment`, `FindSymbol`,
`CountSymbols`, `GetIndSymbol` and `CloseConnection`, from InterfaceLib
or CFragManager. `kReferenceCFrag` gives a connection to the copy
already loaded, if there is one (so a library found by name shares its
data with the one the application imports); `kFindCFrag` only looks;
`kPrivateCFragCopy` loads a separate copy. A connection ID is
`'CF'` in its high half and the library's slot in the low half.
`CloseConnection` runs the library's term routine and unloads it once
nothing imports it and no connection is open. When the application
quits (not when it crashes), every library's term routine runs, the
ones that use others first. The errors are the ones
documented: `cfragNoLibraryErr` (-2804), `cfragNoSymbolErr` (-2802),
`cfragConnectionIDErr` (-2801), `cfragFragmentFormatErr` (-2806), `cfragUnresolvedErr` (-2807),
`cfragImportTooOldErr` and `cfragImportTooNewErr` (-2813, -2814),
`cfragInitLoopErr` (-2815), `cfragInitFunctionErr` (-2821),
`cfragArchitectureErr` (-2823) and `cfragNoPrivateMemErr` (-2809).
Symbols from a built-in library are transition vectors only.

### MathLib

MathLib's functions are worked out with Ninefold's 80-bit SANE
arithmetic (milestone 8g) and rounded once to double, so the results
are those of `fp.h` on a Power Macintosh, give or take the last bit
for the transcendental ones: `sqrt`, `sin`, `cos`, `tan`, `asin`,
`acos`, `atan`, `atan2`, `sinh`, `cosh`, `tanh`, `asinh`, `acosh`,
`atanh`, `exp`, `exp2`, `expm1`, `log`, `log2`, `log10`, `log1p`,
`logb`, `pow`, `hypot`, `fabs`, `floor`, `ceil`, `trunc`, `rint`,
`nearbyint`, `round`, `rinttol`, `roundtol`, `fmod`, `remainder`,
`copysign`, `fdim`, `fmax`, `fmin`, `nextafterd`, `ldexp`, `scalb`,
`frexp`, `modf`, and `__isnand`, `__isfinited`, `__isnormald`,
`__signbitd`. Each follows the rounding mode in the application's
FPSCR, and raises its exception flags there (inexact, overflow,
underflow, division by zero, invalid), as the C99 Annex F special cases
say (`pow(-8, 1.0/3)` is a NaN with invalid; `pow(-0, -3)` is -infinity
with division by zero).

`tests/host/test_mathlib.c` checks about 470,000 results and sets of
flags against the host's C library: the exact functions (`sqrt`,
rounding, `fmod`, `remainder`, `fdim`, `ldexp` and the like) bit for
bit and with all five exception flags the same, in each of the four
rounding modes; the elementary ones within 2 units in the last place of
glibc (where they differ, a 50-digit computation found Ninefold's result
the closer one in the cases checked), with the same invalid and
division-by-zero flags; over ordinary values and the special ones
(zeros, infinities, NaNs, denormals, the edges of each function).
Their inexact, overflow and underflow flags aren't compared: glibc's
follow its own rounding of results a bit or two away.

Not there: `__fpclassifyd` and `relation`, whose return values Ninefold
can't check against a published source; `gamma`, `lgamma`, `erf`,
`erfc`; the `long double` forms; and the decimal conversions
(`dec2num`, `num2dec` and the like).

### Abacus and AbacusLib

The sample: an application, Abacus, and a shared library of its own,
AbacusLib (`apps68k/retro68/abacus`), PowerPC only. AbacusLib is built
the way Retro68's SharedLibrary sample shows (an XCOFF shared object
with an export list, MakePEF, then Rez with a `'cfrg'` naming it), and
imports `pow` from MathLib in turn. Its init routine keeps the name it
was started under, and its term routine leaves its count of calls in
`ApplScratch` as Abacus quits. Abacus imports AbacusLib and
MathLib, and shows five lines: calls into AbacusLib; `sqrt` and `sin`
from MathLib; an AbacusLib call that uses MathLib; AbacusLib found
again by name (`GetSharedLibrary`, `FindSymbol`, `CountSymbols`), with
its count of calls showing it is the same copy; and
`GetSharedLibrary("NoSuchLib")`, which gives -2804. On the card both
files go in `Applications/Test Programs/PowerPC/`, the library with the Finder's
shared-library icon (two pieces fitted together); opening it shows its
details rather than starting Abacus.

`test_mac68k` runs it with the same checks: each line (the library's
name coming from its init routine), its count still going after Again,
the term routine's mark after Command-Q, the loaded libraries the same after
`CloseConnection`, and, with AbacusLib hidden, a launch refused with
the message above. `tests/host/test_pef.c` checks the exports by index
and the imported-library list.

### StdCLib

StdCLib is the C library that MPW-built PowerPC applications import
(`printf`, `fopen`, `malloc`, `strtod` and the rest). Ninefold's is a
clean-room one (`src/ppc/stdclib.c`, original code written from the C
standard and the MPW conventions, no Apple source): a built-in library
like MathLib, whose calls run in the kernel with the application's
memory reached through checked guest addresses. A bad pointer ends the
application with a message ("it gave StdCLib memory outside its own")
rather than touching anything else.

What it has (111 functions and two data symbols, `errno` and `_iob`):

* **Memory and strings**: the `mem*` and `str*` functions, `strtok`,
  `strerror`; `malloc`, `calloc`, `realloc` and `free` on the
  application's heap (`NewPtr`).
* **Numbers**: `atoi`, `atol`, `atof`, `strtol`, `strtoul`, `strtod`,
  `abs`, `labs`, `div`, `ldiv`, `rand`, `srand`; `qsort` and `bsearch`,
  calling the application's comparison function through Mixed Mode.
* **The program**: `exit`, `abort`, `atexit` (run in reverse order as
  the application quits), `getenv` (always NULL), `system`.
* **ctype**: `isalpha` and the rest, `toupper`, `tolower`, as functions.
* **stdio**: `fopen`, `freopen`, `fclose`, `fread`, `fwrite`, `fgetc`,
  `fgets`, `fputc`, `fputs`, `getc`, `getchar`, `gets`, `putc`,
  `putchar`, `puts`, `ungetc`, `fseek`, `ftell`, `fgetpos`, `fsetpos`,
  `rewind`, `feof`, `ferror`, `clearerr`, `fflush`, `remove`, `rename`,
  `setbuf`, `setvbuf`, `_filbuf`, `_flsbuf`; the `printf` and `scanf`
  families, `snprintf` and `vsnprintf` included; `perror`. Files are
  opened through the File Manager in the application's default folder;
  a new file is made `'TEXT'`. `stdout` and `stderr` go, a line at a
  time, to the serial log, marked with the application's name.
* **Time**: `time`, `clock`, `difftime`, `mktime`, `localtime`,
  `gmtime`, `asctime`, `ctime`, `strftime`; `setlocale` (the "C" locale
  only).

It follows MPW's conventions: `'\n'` is 13 and `'\r'` 10, so text files
have Mac line ends; `time_t` counts seconds since 1904 in local time;
`clock()` counts ticks (60 a second); `long` is 32 bits and `long
double` is taken as `double`; `errno` takes the Unix numbers. The
kernel has no floating-point registers, so `printf`'s `%e`, `%f` and
`%g` and `strtod` work in integers with exact big-number arithmetic:
both round correctly, halfway cases included.

`tests/host/test_stdclib.c` checks about 360,000 results against the
host's C library (glibc): 60,000 `printf` formats (20,000 integer,
40,000 double, with every flag, width and precision), 20,000 `strtod`
texts (halfway cases among them), 20,000 `strtol`/`strtoul` strings,
`sscanf`, the string and ctype functions, `malloc`, `qsort` and
`bsearch`, files on an in-memory disk, the time functions against
`gmtime_r`, and the double-to-single rounding `%f` scanning needs.

The sample is Tally (`apps68k/retro68/tally`), a PowerPC application
whose every C call goes to StdCLib: Retro68 has no StdCLib to link
against, so Tally links against a stub library of that name (an export
list, nothing more), placed before Retro68's own C library. Its window
shows five lines: `sprintf` with several formats; a file written with
`fprintf`, read back with `fgets` and `strtod`; `qsort` and `bsearch`;
`errno` after opening a missing file; and the date from `time`,
`localtime` and `strftime`, with a count of runs. Each line is printed
to `stdout` too, so it appears in the serial log. `test_mac68k` runs
it and checks each line.

Not there yet: `setjmp`/`longjmp`, `signal`/`raise`, `localeconv`,
the ctype tables (`__p_CType`, for macros that index them; the
functions work), hexadecimal floats (`%a`), `stdin` input (reading it
gives end of file), `wchar_t` functions, and time zones (`gmtime` is
`localtime`), `tmpnam`, `tmpfile`. `FILE`s are 24 bytes in `_iob[20]`
with `_cnt` kept at 0, so `getc` and `putc` macros always call
`_filbuf` and `_flsbuf`; Ninefold's layout is its own reading of MPW's,
not checked against MPW's headers, so code that reaches into `FILE`
for anything else may not work. Tally is the only application it has
been run with: MPW-built applications haven't been tried.

### Open Transport (0.54)

Open Transport was the Mac's networking from System 7.5.2 on: endpoints
in the X/Open Transport Interface's style, notifiers for asynchronous
work, and Internet services for names. Ninefold's
(`src/mac68k/opentransport.inc`) is **not** Apple's Open Transport and has
no Apple code: it is the calls an application makes, written from
Inside Macintosh: Networking with Open Transport and answered by
Ninefold's own TCP/IP stack ([NETWORK.md](NETWORK.md)). There is no
STREAMS underneath, no modules and no AppleTalk. It was for PowerPC
applications only at first; 68k ones have MacTCP's driver since 0.55
([MAC68K.md](MAC68K.md#mactcp-055)), and since 0.58 the same Open
Transport calls through Ninefold's own glue, if they are built from
source with it ([MAC68K.md](MAC68K.md#open-transport-058)).

**The libraries.** An application imports the calls by name from
`OpenTransportLib` and `OpenTptInternetLib` (Open Transport 1.1's
libraries) or `OTClientLib`, `OTClientUtilLib`, `OTUtilityLib` and
`OTInetClientLib` (1.3's, which added the `...InContext` calls). Ninefold
answers all 88 of its calls from whichever of them the application
names. Applications built with Open Transport 1.1's interfaces reach the
opening calls (`InitOpenTransport`, `OTOpenEndpoint`, `OTAlloc`...)
through static glue that calls private entry points
(`InitOpenTransportPriv`, `OTOpenEndpointPriv` and others). Their
arguments were never documented, so Ninefold doesn't have them, and such
an application is refused with the missing call's name. Ones built with
1.3's interfaces call the documented `...InContext` versions, which are
there.

**What is there:**

* **Endpoints** for `"tcp"` and `"udp"` (`OTCreateConfiguration` takes
  the last part of a path, so `"ip,tcp"` and `"tcp(NoDelay=1)"` are TCP):
  `OTOpenEndpoint`, `OTAsyncOpenEndpoint` (and their `InContext`
  versions), `OTCloseProvider`, `OTBind`, `OTUnbind`, `OTConnect`,
  `OTRcvConnect`, `OTListen`, `OTAccept`, `OTSnd`, `OTRcv`,
  `OTSndUData`, `OTRcvUData`, `OTSndOrderlyDisconnect`,
  `OTRcvOrderlyDisconnect` (a half close: Ninefold's stack gained
  `tcp_shutdown` for it), `OTSndDisconnect`, `OTRcvDisconnect`,
  `OTLook`, `OTGetEndpointState`, `OTCountDataBytes`,
  `OTGetEndpointInfo`, `OTGetProtAddress`, `OTAlloc`, `OTFree`, and
  the modes (`OTSetSynchronous`, `OTSetAsynchronous`, `OTSetBlocking`,
  `OTSetNonBlocking`, `OTInstallNotifier`, `OTUseSyncIdleEvents`...).
  Addresses are `InetAddress`es or `DNSAddress`es (`"host.name:port"`,
  looked up as part of `OTConnect`).
* **The Internet services** (`OTOpenInternetServices`, with
  `kDefaultInternetServicesPath` or `"dnr"`): `OTInetStringToAddress`,
  synchronous or asynchronous, `OTInetGetInterfaceInfo`, and the address
  helpers `OTInetHostToString`, `OTInetStringToHost`,
  `OTInitInetAddress`, `OTInitDNSAddress`.
* **The utilities**: `OTAllocMem`, `OTFreeMem`, `OTMemcpy`, `OTMemmove`,
  `OTMemset`, `OTMemzero`, `OTMemcmp`, the `OTStr...` calls, time stamps
  (in microseconds) and elapsed times, `OTAtomicAdd8/16/32`, the LIFO
  lists, `OTReverseList`, `OTIdle`, `OTDelay`.

**Modes, as the book has them.** A synchronous call waits for its work
(a bind, a connection's answer, a name); an asynchronous one returns at
once and the notifier hears later (`T_OPENCOMPLETE`, `T_BINDCOMPLETE`,
`T_ACCEPTCOMPLETE`, `T_DNRSTRINGTOADDRCOMPLETE`...). Blocking applies to
the calls that wait for data: `OTSnd`, `OTRcv`, `OTListen`, `OTRcvUData`
wait in blocking mode and return `kOTNoDataErr` or `kOTFlowErr`
otherwise. `OTConnect` goes by the mode alone, as the book describes it:
synchronous, it returns once the connection is made or refused (blocking
or not; ssheven depends on this); asynchronous, at once with
`kOTNoDataErr`. Endpoints start synchronous and non-blocking,
as Open Transport's did. While a call waits, the other applications run,
as they do while one waits in `WaitNextEvent`.

**Notifiers** get `T_DATA`, `T_CONNECT`, `T_ORDREL`, `T_DISCONNECT`,
`T_LISTEN`, `T_GODATA` and `T_PASSCON` as well as the completions. They
run between slices of the application's own code (never inside an Open
Transport call it is making, which is what Open Transport's deferral
promised) and in `OTIdle`; while the application sits in
`WaitNextEvent`, at its next slice. Each event is told once, until its
condition clears: `T_DATA` again only after everything has been read.

**Not there:** options (`OTOptionManagement`; `TCall`s' option buffers
are left empty), expedited data, `OTInetAddressToName` (the stack has no
reverse lookup), `OTInetMailExchange` and `OTInetQuery`, AppleTalk and
serial endpoints, configurations beyond a name, ports, timer and deferred
tasks, and accepting a connection on the listening endpoint itself (a
second endpoint is needed, as most programs do anyway). A listener
queues up to 8 callers. `TDiscon.reason` is the BSD error number
(61 for a refused connection).

**Wire** (`apps68k/retro68/wire`) is the sample: an application
using Open Transport as the book shows, for the PowerPC and, since 0.58,
the 68k. Retro68 has import libraries for
`OpenTransportLib` and `OpenTptInternetLib` but no Open Transport
headers, so Wire declares what it uses itself (`ot.h`, from the book)
and links against small stand-ins for `OTClientLib`, `OTClientUtilLib`
and `OTInetClientLib` (export lists, nothing more, like Tally's StdCLib).
Its window shows the interface; `example.com` looked up; a synchronous,
blocking `HEAD /` to it with an orderly release both ways; the same done
again asynchronously by a notifier alone (open, bind, connect to a DNS
address, send, receive, release); a DNS question it builds and sends
itself over UDP; a server on port 7007 whose listener's notifier accepts
callers on a worker endpoint that echoes them; the utilities; and two
errors, a name that isn't there and a connection refused at the router's
port 81. `test_mac68k` runs it over a made-up network (a fake of the
stack's calls with a web server, a DNS server, a router that refuses and
a caller on port 7007, giving data in small pieces) and checks every
line, the bytes that crossed and that quitting closes everything. In
QEMU's Raspberry Pi there is no network card, so on the card under QEMU
it reports "no interface" and `kENETDOWNErr`; **it has not yet been run
on a real Pi with a network**.

### What doesn't work yet (shared libraries)

* **Data imports from the built-in libraries**, except StdCLib's
  `errno` and `_iob` (InterfaceLib has hardly any: see
  [Low memory](#low-memory)); a library of
  the program's own may export data, which Retro68 can't make.
* **No sharing between applications.** Each has its own copy of every
  library, including the ones whose `'cfrg'` asks for global sharing.
* **Libraries Ninefold doesn't provide**: QuickTime and the rest
  (Open Transport came in 0.54, above). Weak imports of them load
  as 0.
* Retro68's MakePEF writes "no main" as section 1, offset -1, where the
  book says section -1; the loader takes either. MakePEF names no init
  or term routine either: `tools/pefentry.py Lib.pef --init f --term g`
  points them at exported routines, as the Mac OS linkers' `-init` and
  `-term` did.

## The translator (milestone 10)

Since 0.50, PowerPC code on the Pi is not only interpreted: a translator
(`src/ppc/jit.c`, original code) turns it into AArch64 code a block at a
time and runs that. A block is up to 32 PowerPC instructions, ending at a
branch. Translated blocks are kept (4 MB of code for each PowerPC program,
emptied when it fills up), so a loop is translated once.

| | |
|---|---|
| `src/ppc/jit.h`, `src/ppc/jit.c` | the translator: original code, from the Arm and PowerPC architecture books |
| `tests/host/test_ppcjit.c` | its test: random programs run by the interpreter and by the translator, compared |

**What it translates:** the instructions programs spend most of their time in:
* integer arithmetic, with the carrying and extended forms and the `.`
  forms;
* multiply and divide;
* logical instructions, rotates, shifts and `cntlzw`;
* compares, and the condition-register instructions (`mcrf`, `crand`
  and the rest, `mfcr`, `mtcrf`);
* `mfspr` and `mtspr` for LR, CTR and XER;
* every load and store of bytes, halfwords and words, including
  byte-reversed, update and indexed forms;
* `lmw` and `stmw`;
* floating point (0.50.2): every load and store (single ones are
  widened and narrowed by the interpreter's own routines), and every
  arithmetic, compare, conversion, move and FPSCR instruction the
  interpreter has; see below;
* the cache hints, which do nothing;
* every branch.

**What it leaves to the interpreter:** everything else:
* the `o` forms, which set XER's OV;
* traps and `sc`;
* `lwarx` and `stwcx.`;
* the string instructions;
* `dcbz`;
* `mftb`.

A block stops before such an instruction, the interpreter runs that one,
and translation carries on after it. A load or store outside the
program's memory, and a division the architecture leaves undefined, also
go back to the interpreter, which then does exactly what it always did.
So after each block the processor is in the state the interpreter would
have left, and exceptions are the interpreter's.

**Floating point (0.50.2).** The translated code does not do the
arithmetic itself: it calls the interpreter's own routines in
`fpu.inc` (IEEE arithmetic done with integers, with the whole FPSCR)
straight from the block, without going back to Ninefold. So the results,
the rounding, NaNs and every FPSCR bit are exactly the interpreter's, and
blocks no longer stop at each floating-point instruction, so they stay
long and stay linked. `fmr` is a plain copy. Forms the interpreter treats
as illegal (`fsqrt`, for example) are still left to it. The random test
mixes these instructions in, from FPRs holding zeros, infinities, NaNs,
denormals and ordinary numbers, with random rounding modes, enables and
sticky bits.

This made a floating-point loop about 1.7 times as fast as the
interpreter under qemu-aarch64 (1.1 times while the translator stopped
at each floating-point instruction).

**The Pi's own FPU (0.51.3).** Since 0.51.3 the commonest arithmetic is
done by the Cortex-A72's floating-point unit, inline in the block:
`fadd`, `fsub`, `fmul`, `fdiv`, `fmadd`, `fmsub`, `fnmadd`, `fnmsub`,
their single-precision (`...s`) forms, and `frsp`. The PowerPC rules are
kept exactly; everything the fast path cannot vouch for goes to the
soft-float routines above, as before. The method:

* **When.** Only when the FPSCR's rounding mode is round-to-nearest and
  no exception is enabled (its low byte is 0, as Mac OS programs run),
  the instruction does not set CR1 (no `.` form), and every operand has
  an exponent in a safe middle range (for doubles, roughly 2^-511 to
  2^512; tighter for single precision). Then the result cannot overflow,
  underflow, be denormal, infinite or NaN, so no invalid, overflow,
  underflow or zero-divide case arises. Anything else (zeros, infinities,
  NaNs, denormals, huge or tiny values, other rounding modes, enabled
  exceptions) takes the soft-float path.
* **The inexact bits.** The PowerPC records whether a result was rounded
  (FI, and XX sticky, and FX when XX is new) and whether it was rounded
  up in magnitude (FR). AArch64 does not report the direction, and its
  FPSR is not used at all: Ninefold computes the rounding error exactly
  with error-free transformations. For add and subtract that is TwoSum;
  for multiply `fma(a, c, -p)`; for divide `fma(-q, b, a)`; for the fused
  forms the ErrFma algorithm of Boldo and Muller (IEEE Transactions on
  Computers 60(2), 2011). The sign of the error, against the sign of the
  result, gives FR; an error of zero means exact.
* **Single precision.** A `...s` instruction is done in double precision,
  rounded to odd (truncate, and set the last bit if anything was lost),
  then converted to single. Double has more than twice single's
  precision plus two bits, so this double rounding gives the correctly
  rounded single result, as the 750 does. FI and FR then come from the
  conversion and the error before it together.
* **FPSCR.** FPRF is set to normal positive or normal negative; FI, FR,
  XX and FX as above; the other bits are left as they were.

The FPCR is set to 0 at boot (round to nearest, no flush-to-zero, no
default NaN). The kernel is built with `-mgeneral-regs-only`, so nothing
else in it touches the FP registers; the translated code keeps nothing
in them between instructions, and PowerPC programs run only on the
desktop thread, which stays on core 0. So the FP registers need no
saving when the kernel switches threads.

Under qemu-aarch64 the floating-point loop now runs about 5.7 times as
fast as the interpreter (it was 1.7). That is not yet measured on a real
Pi. The random test has a second pass for it: programs of mostly these
instructions, with round-to-nearest and nothing enabled, and values in
and just outside the fast path's range, some with few significant bits
so that exact results and ties come up. Every register and the FPSCR are
compared with the interpreter bit for bit, so both paths are checked. (A
deliberately wrong FR bit in the fast path fails it within a few hundred
programs.)

**Blocks linked together (0.50.1).** A block that ends by going to a
known address (a branch, the instruction after a branch not taken, or the
end of a long block) leaves through a slot. The first time it does, Ninefold
turns that slot into a branch straight to the next block, so a loop runs
from block to block without coming back to C. Each such exit still counts
its instructions and goes back to Ninefold once the budget it was given is
spent (`cpu->jit_limit`), so programs still share the processor.
Returns through LR or CTR, whose target can change, are not linked.

The PowerPC registers stay in memory (the `struct ppc_cpu`), and every
translated instruction loads and stores the ones it uses. That is simple
and easy to check. Keeping registers in AArch64 registers across a block
would be faster again; it is not done yet.

**Code that changes.** A program that writes instructions must run
`icbi` before it runs them, as on a real PowerPC; the translator then
forgets every block. It also forgets them when Ninefold loads a shared
library. Each translated block goes through `dc cvau` / `ic ivau` before
it runs.

**How it is checked.** `make test-ppcjit`, also part of `make test`,
builds `tests/host/test_ppcjit.c` for AArch64 Linux and runs it under
`qemu-aarch64`. It needs `apt install gcc-aarch64-linux-gnu
qemu-user-static`, and is skipped without them. The test does three things:
* It makes thousands of random programs of 40 instructions, run from
  random registers and memory. The programs mix translated instructions
  (with registers pointing into memory, so loads and stores happen, and
  some that fault), instructions only the interpreter runs, and forward
  branches of every kind.
* It runs each program twice, by the interpreter alone and with the
  translator, and checks that every register, the instruction count, any
  exception and every byte of memory agree.
* Half of the translated runs stop every few instructions, so they also
  stop in the middle of linked blocks.
* It also runs hand-written programs (a CTR loop, calls and returns,
  code rewritten and then announced with `icbi`) and times an integer
  loop and a floating-point loop both ways.

Under qemu-aarch64 the translator runs the integer loop about 13 times
as fast as the interpreter without linked blocks, and about 35-40 times
with them; the floating-point loop about 5.7 times (1.7 before 0.51.3). How much faster a
real Pi is depends on the program.
On the card, Almanac for PowerPC starts and runs with the translator.

**Turning it off.** Put `ppc.jit = off` in `ninefold/settings.txt`.
PowerPC programs are then interpreted, as before 0.50. When a PowerPC
program quits, the serial log says how many blocks were translated and
linked, and how many instructions were left to the interpreter.
