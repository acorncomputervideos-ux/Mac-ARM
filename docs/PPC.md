# PowerPC applications (milestones 9a, 9b and 9c)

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
| `tools/pefinfo.py` | lists a fragment's sections, entry points and imports |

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

Most routines (603 at present) are run through the 68k Toolbox Ninefold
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

* **Only InterfaceLib.** An application that imports any other shared
  library (MathLib, ControlsLib, AppearanceLib, QuickTime, its own
  libraries) is refused, naming the first symbol it needs. Retro68's
  applications link their C library statically and import only
  InterfaceLib (and weakly, a few others).
* **No data imports.** InterfaceLib's low-memory and QuickDraw globals
  (`qd` lives in the application, as on Mac OS) are not exported as
  data symbols.
* **Register-based callbacks.** Mixed Mode handles the Pascal and C
  conventions on the stack; procInfos for register-based routines
  (some definition procedures and low-level hooks) are not supported,
  nor are `CallUniversalProc`s with more than 13 arguments.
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
the card in `Applications/PowerPC/`. `make test` runs each again in the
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
