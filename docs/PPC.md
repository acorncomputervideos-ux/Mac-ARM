# The PowerPC interpreter (milestones 9a and 9b)

Milestone 9 runs classic PowerPC applications. Its first piece,
milestone 9a, is the processor: an interpreter for the 32-bit PowerPC
instructions an application runs in user state, in `src/ppc/`;
milestone 9b adds its floating point. Nothing runs on it yet: the PEF loader, the Code Fragment Manager and the
Toolbox calls from PowerPC code come next (see [ROADMAP.md](ROADMAP.md)).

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
