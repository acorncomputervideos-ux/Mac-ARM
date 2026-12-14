#!/usr/bin/env python3
"""Reference results for the 68000/68020 interpreter (original code;
docs/M68K.md).

    m68k_oracle.py MODEL OUT [STATES]     MODEL: 68000 or 68020

Needs the Unicorn engine (pip install unicorn): QEMU's 68k CPU models as
a library. It is used here only as an independent reference while
testing; nothing from it is built into Ninefold.

For every opcode word (line F left out: QEMU's models, its 68000 too,
have a floating point unit and Ninefold's has none) it makes
STATES random machine states, runs one instruction in Unicorn and writes
what happened to OUT, which tests/host/test_m68k.c replays through the
interpreter. A record whose instruction strays outside the test memory is
marked "skip", and one whose result Motorola leaves undefined (ABCD, SBCD
and NBCD on digits above 9, a 64-bit MULx.L into one register, MOVES
with its own address register) "undefined".

Unicorn's SR register read leaves out flags QEMU computes lazily (and
spoils them), so the
condition codes are read the way a program would: by running MOVE from
SR (68000) or MOVE from CCR (68020) after the instruction.

Unicorn occasionally crashes (a segmentation fault inside the library,
which depends on what it ran before) and hangs on a few instructions. So the work is done by worker
processes, one per range of opcodes, that send each record as soon as it
is made; when a worker dies or goes quiet the record it was on is left out (and
counted) and a new worker carries on after it. The random states depend
only on the opcode, so the output is the same however the work is split.
"""
import os
import random
import select
import struct
import subprocess
import sys

MAGIC = b"M68V"
VERSION = 2
MEM_SIZE = 0x100000          # what is mapped; everything else faults
CODE = 0x40000               # the instruction under test
STUB = 0x0800                # MOVE SR/CCR,$0F00.W
FLAGS_AT = 0x0F00
WINDOW = 0x10000             # 64 KB of random data
WINDOW_SIZE = 0x10000
IMAGES = 16                  # memory images, from xorshift32 seeds 1..16
CODE_BYTES = 22              # an opcode word and up to 10 extension words
WORKERS = 4
TIMEOUT = 20                 # seconds without a record before a worker is taken to hang

ST_OK, ST_EXCEPTION, ST_SKIP, ST_UNDEFINED = 0, 1, 2, 3


def undefined(code, d, reads):
    """Whether Motorola leaves this instruction's result undefined."""
    op, ext = code[0] << 8 | code[1], code[2] << 8 | code[3]
    bcd = bcd_operands(op, d, reads)
    if bcd is not None and any(b >> 4 > 9 or b & 15 > 9 for b in bcd):
        return True
    # MOVES between An and -(An)/(An)+ of the same An
    if (op & 0xFF00) == 0x0E00 and (op >> 6) & 3 != 3 and (op >> 3) & 7 in (3, 4) and \
            ext & 0x8000 and (ext >> 12) & 7 == op & 7:
        return True
    # MULU.L, MULS.L with a 64-bit product in one register
    return bool((op & 0xFFC0) == 0x4C00 and ext & 0x400 and (ext >> 12) & 7 == ext & 7)


def bcd_operands(op, d, reads):
    """The operand bytes of ABCD, SBCD or NBCD, or None for another instruction."""
    if (op & 0xF1F0) in (0xC100, 0x8100):           # ABCD, SBCD
        if op & 8:
            return reads
        return [d[op & 7] & 0xFF, d[(op >> 9) & 7] & 0xFF]
    if (op & 0xFFC0) == 0x4800:                     # NBCD
        return [d[op & 7] & 0xFF] if (op & 0x38) == 0 else reads
    return None


def image(seed):
    """The data window's bytes for image `seed` (xorshift32, as test_m68k.c)."""
    x = seed
    out = bytearray(WINDOW_SIZE)
    for i in range(WINDOW_SIZE):
        x ^= (x << 13) & 0xffffffff
        x ^= x >> 17
        x ^= (x << 5) & 0xffffffff
        out[i] = x & 0xff
    return bytes(out)


def ext_word(rng):
    k = rng.random()
    if k < 0.35:
        return rng.randrange(0x10000)
    if k < 0.65:
        return rng.randrange(0x100)              # small displacements, counts, masks
    if k < 0.85:
        return 0x0001                            # high word of an address in the window
    return rng.randrange(0x0100, 0x8000) & ~1


def data_reg(rng):
    k = rng.random()
    if k < 0.3:
        return rng.randrange(0x100)
    if k < 0.45:
        return rng.choice([0, 1, 0x7f, 0x80, 0xff, 0x7fff, 0x8000, 0xffff, 0x7fffffff, 0x80000000,
                           0xffffffff, 0x10000, 0xffff8000])
    if k < 0.7:
        return WINDOW + rng.randrange(0x100, WINDOW_SIZE - 0x100)
    return rng.randrange(1 << 32)


def addr_reg(rng, even):
    a = WINDOW + rng.randrange(0x200, WINDOW_SIZE - 0x200)
    return a & ~1 if even else a


def opcodes(is020):
    return [op for op in range(0x10000) if op >> 12 != 0xF]


def states_for(model, states, op):
    """The STATES random machine states for `op`, None for one not run."""
    is020 = model == 68020
    rng = random.Random((model << 20) ^ (states << 16) ^ op)
    out = []
    for _ in range(states):
        img = rng.randrange(IMAGES)
        sup = rng.random() < 0.2
        ccr = rng.randrange(32)
        sr = ccr | (0x2000 | rng.randrange(8) << 8 if sup else 0)
        d = [data_reg(rng) for _ in range(8)]
        a = [addr_reg(rng, not is020) for _ in range(8)]
        usp = addr_reg(rng, True)
        if not sup:
            usp = a[7]
        code = struct.pack(">H", op) + b"".join(struct.pack(">H", ext_word(rng))
                                                  for _ in range((CODE_BYTES - 2) // 2))
        # what this harness can't compare: STOP, RESET, MOVE USP in supervisor state
        if op in (0x4E72, 0x4E70) or (sup and (op & 0xFFF0) == 0x4E60):
            out.append(None)
        else:
            out.append((img, sr, usp, d, a, code))
    return out


def worker(model, states, ops):
    """Run the (op, first k) list; write one frame per (op, k) to stdout."""
    from unicorn import (UC_ARCH_M68K, UC_HOOK_INTR, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE,
                         UC_MODE_BIG_ENDIAN, Uc, UcError)
    from unicorn.m68k_const import (UC_CPU_M68K_M68000, UC_CPU_M68K_M68020, UC_M68K_REG_A0,
                                    UC_M68K_REG_D0, UC_M68K_REG_PC, UC_M68K_REG_SR)
    is020 = model == 68020
    images = [image(s + 1) for s in range(IMAGES)]
    stub = struct.pack(">HH", 0x42F8 if is020 else 0x40F8, FLAGS_AT)
    out = sys.stdout.buffer

    writes = {}
    reads = []
    intr = []
    recording = [True]

    def on_write(u, access, addr, size, value, data):
        if recording[0]:
            for i in range(size):
                writes[addr + i] = (value >> (8 * (size - 1 - i))) & 0xff

    def on_read(u, access, addr, size, value, data):
        if recording[0]:
            reads.extend(u.mem_read(addr, size))

    def on_intr(u, n, data):
        intr.append(n)
        u.emu_stop()

    uc = Uc(UC_ARCH_M68K, UC_MODE_BIG_ENDIAN)
    uc.ctl_set_cpu_model(UC_CPU_M68K_M68020 if is020 else UC_CPU_M68K_M68000)
    uc.mem_map(0, MEM_SIZE)
    uc.hook_add(UC_HOOK_MEM_WRITE, on_write)
    uc.hook_add(UC_HOOK_MEM_READ, on_read)
    uc.hook_add(UC_HOOK_INTR, on_intr)

    for op, first_k in ops:
        for k, st in enumerate(states_for(model, states, op)):
            if k < first_k:
                continue
            if st is None:
                out.write(struct.pack("<I", 0))
                out.flush()
                continue
            img, sr, usp, d, a, code = st
            uc.mem_write(0, bytes(WINDOW))
            uc.mem_write(STUB, stub)
            uc.mem_write(CODE, code + b"\x4e\x71" * 4)
            uc.mem_write(WINDOW, images[img])
            uc.reg_write(UC_M68K_REG_SR, 0)
            uc.reg_write(UC_M68K_REG_A0 + 7, usp)
            uc.reg_write(UC_M68K_REG_SR, sr)
            for i in range(8):
                uc.reg_write(UC_M68K_REG_D0 + i, d[i])
                uc.reg_write(UC_M68K_REG_A0 + i, a[i])
            uc.reg_write(UC_M68K_REG_PC, CODE)
            uc.ctl_flush_tb()           # Unicorn caches translated code by address
            writes.clear()
            reads.clear()
            intr.clear()
            recording[0] = True
            status = ST_OK
            try:
                uc.emu_start(CODE, 0xFFFFFFFF, count=1)
            except UcError:
                status = ST_SKIP
            if intr:
                status = ST_EXCEPTION if status == ST_OK else status
            vector = intr[0] if intr else 0
            pc = uc.reg_read(UC_M68K_REG_PC)
            regs_d = [uc.reg_read(UC_M68K_REG_D0 + i) for i in range(8)]
            regs_a = [uc.reg_read(UC_M68K_REG_A0 + i) for i in range(8)]
            ccr_out = 0
            if status != ST_SKIP:
                recording[0] = False
                try:
                    intr.clear()
                    uc.reg_write(UC_M68K_REG_PC, STUB)
                    uc.emu_start(STUB, 0xFFFFFFFF, count=1)
                    ccr_out = uc.mem_read(FLAGS_AT + 1, 1)[0]
                    if intr:
                        status = ST_SKIP
                except UcError:
                    status = ST_SKIP
            # only now: reading SR spoils flags Unicorn has not worked out yet
            sys_byte = uc.reg_read(UC_M68K_REG_SR) & 0xFF00
            if status == ST_OK and not (0 <= pc < MEM_SIZE):
                status = ST_SKIP
            if status != ST_SKIP and undefined(code, d, reads):
                status = ST_UNDEFINED
            w = sorted(writes.items())
            rec = struct.pack("<BBHHII", status, vector, img, sr, usp, CODE)
            rec += struct.pack("<8I", *d) + struct.pack("<8I", *a) + code
            rec += struct.pack("<HI", sys_byte | ccr_out, pc)
            rec += struct.pack("<8I", *regs_d) + struct.pack("<8I", *regs_a)
            rec += struct.pack("<H", len(w)) + b"".join(struct.pack("<IB", ad, v) for ad, v in w)
            out.write(struct.pack("<I", len(rec)) + rec)
            out.flush()
            for ad in writes:                   # put back what lies outside the rewritten areas
                if not (WINDOW <= ad < WINDOW + WINDOW_SIZE) and ad >= 0x10000 and ad < MEM_SIZE:
                    uc.mem_write(ad, b"\0")


def run_range(model, states, ops, lost):
    """Records for `ops`, restarting the worker past any record that crashes it."""
    recs = []
    flat = [(op, k) for op in ops for k in range(states)]
    pos = 0                                     # index into flat
    while pos < len(flat):
        todo = []
        for op, k in flat[pos:]:
            if not todo or todo[-1][0] != op:
                todo.append((op, k))
        arg = ",".join("%x:%d" % t for t in todo)
        p = subprocess.Popen([sys.executable, os.path.abspath(__file__), "--worker", str(model),
                              str(states), arg], stdout=subprocess.PIPE)
        fd = p.stdout.fileno()
        buf = b""
        while pos < len(flat):
            if not select.select([fd], [], [], TIMEOUT)[0]:
                p.kill()                        # Unicorn hangs on a few instructions
                break
            more = os.read(fd, 1 << 16)
            if not more:
                break
            buf += more
            while len(buf) >= 4:
                n = struct.unpack("<I", buf[:4])[0]
                if len(buf) < 4 + n:
                    break
                if n:
                    recs.append(buf[4:4 + n])
                buf = buf[4 + n:]
                pos += 1
        p.stdout.close()
        p.wait()
        if pos < len(flat):
            lost.append(flat[pos])
            pos += 1
    return recs


def main(argv):
    if len(argv) > 1 and argv[1] == "--worker":
        ops = [(int(o, 16), int(k)) for o, k in (t.split(":") for t in argv[4].split(","))]
        worker(int(argv[2]), int(argv[3]), ops)
        return
    if len(argv) < 3:
        sys.exit(__doc__)
    model = int(argv[1])
    out_path = argv[2]
    states = int(argv[3]) if len(argv) > 3 else 4
    is020 = model == 68020

    from concurrent.futures import ThreadPoolExecutor
    ops = opcodes(is020)
    chunk = 1024
    ranges = [ops[i:i + chunk] for i in range(0, len(ops), chunk)]
    losts = [[] for _ in ranges]
    with ThreadPoolExecutor(WORKERS) as pool:
        futures = [pool.submit(run_range, model, states, r, losts[i]) for i, r in enumerate(ranges)]
        results = []
        for i, f in enumerate(futures):
            results.append(f.result())
            print("m68k_oracle: %d: up to %04x" % (model, ranges[i][-1]), file=sys.stderr)
    recs = [r for rs in results for r in rs]
    lost = [x for l in losts for x in l]

    with open(out_path, "wb") as f:
        f.write(MAGIC + struct.pack("<HHI", VERSION, 20 if is020 else 0, len(recs)))
        for r in recs:
            f.write(r)
    print("m68k_oracle: %s: %d records for the %d, %d left out (Unicorn crashed or hung on them%s)"
          % (out_path, len(recs), model, len(lost),
             (": " + " ".join("%04x" % op for op, _ in lost[:12])) if lost else ""))


if __name__ == "__main__":
    main(sys.argv)
