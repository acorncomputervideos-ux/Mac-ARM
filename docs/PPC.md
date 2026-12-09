# The PowerPC interpreter (milestone 9a)

Milestone 9 runs classic PowerPC applications. Its first piece,
milestone 9a, is the processor: an interpreter for the 32-bit PowerPC
instructions an application runs in user state, in `src/ppc/`. Nothing
runs on it yet: the PEF loader, the Code Fragment Manager and the
Toolbox calls from PowerPC code come next (see [ROADMAP.md](ROADMAP.md)).

## What it is, and where it comes from

| | |
|---|---|
| `src/ppc/ppc.h`, `src/ppc/ppc.c` | the interpreter: original code, written for Ninefold |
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
  `sync`, `isync`, `eieio`).

An exception stops the instruction and is handed back to the caller
(`ppc_step` returns it, `cpu->ex` holds SRR0, SRR1's reason bits and the
faulting address): a trap, an illegal or supervisor-only instruction (a
program exception), `sc`, a load, store or fetch the memory callbacks
refuse (DSI, ISI), and the alignment exception.

Not yet: **floating point** is milestone 9b (until then the FP
instructions take the floating-point unavailable exception, as on a
processor with MSR[FP] clear). There is **no AltiVec**, as on a 750: its
instructions are illegal. Nothing supervisor-only, no MMU, no
interrupts, no 601-only POWER instructions.

## How it is checked

Most of the test is a comparison with an independent implementation:
[Unicorn](https://www.unicorn-engine.org/), a library build of QEMU's CPU
models. `tools/ppc_oracle.py` makes random instruction words for each of
the about 130 instructions in its table (each instruction's own fields
random, its reserved bits clear) and random register states (half the
registers pointing into the test memory, so that loads and stores
happen), runs each one in Unicorn as a 750 in user state, and records
the registers after, the bytes stored, or the exception taken.
`tests/host/test_ppc.c` replays every record through Ninefold's
interpreter and compares. With the default 300 states per instruction
that is 45,000 records (about 36,000 replayed, the rest skipped or
undefined), made in under a minute and replayed in a fraction of a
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

Where QEMU and the 750 manual differ, Ninefold follows the manual and
the oracle leaves the records out: QEMU takes the alignment exception for
a misaligned `stwcx.` only when the store would happen. `mtxer` keeps
XER's reserved bits as QEMU does (apart from two of POWER9's), which no
program can tell from the 750.

To run it, install Unicorn for the Python that `make test` uses (the
same as for the 68k interpreter, see [M68K.md](M68K.md)):

    python3 -m venv ~/ninefold-venv && ~/ninefold-venv/bin/pip install unicorn
    make test M68K_PYTHON=~/ninefold-venv/bin/python
    make test M68K_PYTHON=~/ninefold-venv/bin/python PPC_STATES=2000   # more cases

Checked with Unicorn 2.1.4 (2.1.0's `ctl_flush_tb`, which the 68k
oracle uses, is broken; the PPC oracle works on either).

Without Unicorn, `make test` runs the hand-written cases only and says
so.

Results at the time of writing: no differences in the hand-written cases,
nor in any replayed record at 300 states per instruction (35,994
records) or at 2000 (240,415).
