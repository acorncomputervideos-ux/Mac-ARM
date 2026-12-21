#!/usr/bin/env python3
"""Makes src/media/mp3tab.h, the tables of Ninefold's MP3 decoder
(src/media/mp3.c).

    python3 tools/mp3tables.py PDMP3_C MINIMP3_H OUT.h

The facts come from ISO/IEC 11172-3 and 13818-3 (MPEG-1 and MPEG-2 audio
layer III): the Huffman code tables (Annex B, table B.7) and the widths
of the scale factor bands (table B.8 and its MPEG-2 counterparts). They
are read, as data, from two public-domain decoders that list them:

  PDMP3 by Krister Lagerstrom (pdmp3.c, Unlicense): the Huffman trees,
      in the tree form of the ISO reference decoder;
  minimp3 by lieff (minimp3.h, CC0): the band widths for all nine sample
      rates and the MPEG-2 scale factor partitions.

No code is taken from either. The trees are walked here and turned into
Ninefold's own form, and checked: every table must be a complete prefix
code (Kraft sum exactly 1) with each value once. Everything else (the
cosines, windows, powers) is computed here. `make test` checks the
decoder built on these against ffmpeg.
"""
import math
import re
import sys

pdmp3, minimp3, out = sys.argv[1:4]

# ---- Huffman trees ----
src = open(pdmp3, encoding="latin-1").read()
start = src.index("static const unsigned short g_huffman_table[] = {")
end = src.index("};", start)
body = src[start:end]
tables = {}
parts = re.split(r"//\}?,?g_huffman_table_(\d+)\[(\d+)\] = \{", body)
for i in range(1, len(parts), 3):
    num, n, text = int(parts[i]), int(parts[i + 1]), parts[i + 2]
    vals = [int(v, 16) for v in re.findall(r"0x[0-9a-fA-F]+", text)]
    assert len(vals) == n, (num, len(vals), n)
    tables[num] = vals
assert sorted(tables) == [1, 2, 3, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 16, 24, 32, 33], sorted(tables)


def codes(t):
    """Every (bits, value) of a tree in the reference decoder's form."""
    found = []

    def walk(point, bits):
        assert len(bits) <= 19, "too deep"
        e = t[point]
        if e & 0xFF00 == 0:
            found.append((bits, e & 0xFF))
            return
        for bit in (0, 1):
            p = point
            if bit:
                while (t[p] & 0xFF) >= 250:
                    p += t[p] & 0xFF
                p += t[p] & 0xFF
            else:
                while (t[p] >> 8) >= 250:
                    p += t[p] >> 8
                p += t[p] >> 8
            assert p < len(t)
            walk(p, bits + str(bit))

    walk(0, "")
    return found


def tree(cs):
    """Ninefold's form: pairs of int16 (child for 0, child for 1); a child
    >= 0 is a node, < 0 a value: -(value + 1). Node 0 is the root."""
    nodes = [[None, None]]
    for bits, val in cs:
        n = 0
        for k, b in enumerate(bits):
            b = int(b)
            if k == len(bits) - 1:
                assert nodes[n][b] is None
                nodes[n][b] = -(val + 1)
            else:
                if nodes[n][b] is None:
                    nodes.append([None, None])
                    nodes[n][b] = len(nodes) - 1
                n = nodes[n][b]
                assert n >= 0
    for nd in nodes:
        assert None not in nd, "incomplete tree"
    return nodes


trees = {}
for num, t in sorted(tables.items()):
    cs = codes(t)
    kraft = sum(2.0 ** -len(b) for b, _ in cs)
    vals = [v for _, v in cs]
    assert abs(kraft - 1) < 1e-12, (num, kraft)
    assert len(set(vals)) == len(vals), num
    size = 16 if num in (32, 33) else None
    if num in (32, 33):
        assert sorted(vals) == list(range(16)), num
    trees[num] = tree(cs)

# table number -> (tree, linbits), ISO table B.7
LINBITS = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 6, 8, 10, 13, 4, 5, 6, 7, 8, 9, 11, 13]
TREE_OF = {}
for n in range(32):
    if n in (0, 4, 14):
        TREE_OF[n] = None
    elif n >= 24:
        TREE_OF[n] = 24
    elif n >= 16:
        TREE_OF[n] = 16
    else:
        TREE_OF[n] = n

# ---- band widths (minimp3's order of rates) ----
m = open(minimp3, encoding="latin-1").read()


def grab(name, rows, cols):
    s = m.index(name)
    s = m.index("{", s)
    e = m.index("};", s)
    rws = [[int(x) for x in re.findall(r"\d+", r)] for r in re.findall(r"\{([^{}]*)\}", m[s + 1:e])]
    assert len(rws) == rows, (name, len(rws))
    for r in rws:                       # rows end with a 0; pad them to cols
        assert len(r) <= cols, (name, r)
        r += [0] * (cols - len(r))
    return rws


scf_long = grab("g_scf_long[8][23]", 8, 23)
scf_short = grab("g_scf_short[8][40]", 8, 40)
scf_mixed = grab("g_scf_mixed[8][40]", 8, 40)
partitions = grab("g_scf_partitions[3][28]", 3, 28)
for r in scf_long:
    assert sum(r) == 576, r
for r in scf_short:
    assert sum(r) == 576, r
for r in scf_mixed:
    assert sum(r) == 576, r

# the order: 11.025 and 12 kHz share row 0; then 8, 22.05, 24, 16, 44.1, 48, 32 kHz
RATES = [11025, 12000, 8000, 22050, 24000, 16000, 44100, 48000, 32000]
ROW = {11025: 0, 12000: 0, 8000: 1, 22050: 2, 24000: 3, 16000: 4, 44100: 5, 48000: 6, 32000: 7}
# a check against ISO 11172-3 table B.8 for 44.1 kHz, long blocks
acc, cum = 0, []
for w in scf_long[ROW[44100]]:
    cum.append(acc)
    acc += w
assert cum[:23] == [0, 4, 8, 12, 16, 20, 24, 30, 36, 44, 52, 62, 74, 90, 110, 134, 162, 196, 238, 288, 342, 418, 576]


# ---- fixed point ----
def q(x, bits):
    v = int(round(x * (1 << bits)))
    assert -(1 << 31) <= v < (1 << 31), (x, bits)
    return v


POW43 = 8207                            # 8191 + 15 (linbits) + 1
pow43 = [int(round(n ** (4.0 / 3.0) * (1 << 13))) for n in range(POW43)]
assert max(pow43) < (1 << 32)
frac = [q(2 ** (k / 4.0), 30) for k in range(4)]                 # 2^(k/4), Q30
# antialiasing butterflies, ISO table B.9: ci
CI = [-0.6, -0.535, -0.33, -0.185, -0.095, -0.041, -0.0142, -0.0037]
cs = [q(1 / math.sqrt(1 + c * c), 30) for c in CI]
ca = [q(c / math.sqrt(1 + c * c), 30) for c in CI]
# intensity stereo, MPEG-1: is_pos 0..6, kl = r/(1+r), kr = 1/(1+r), r = tan(pos*pi/12)
is1 = []
for p in range(7):
    if p == 6:
        kl, kr = 1.0, 0.0
    else:
        r = math.tan(p * math.pi / 12)
        kl, kr = r / (1 + r), 1 / (1 + r)
    is1.append((q(kl, 30), q(kr, 30)))
# MPEG-2: io^n, io = 2^-0.25 or 2^-0.5, n = 0..32
is2 = [[q(2 ** (-n * (0.25 if s == 0 else 0.5)), 30) for n in range(33)] for s in range(2)]

# IMDCT with windows (ISO 11172-3 2.4.3.4.10.2): out[i] = sum_k in[k] cos(pi/2n (2i+1+n/2)(2k+1)),
# block types 0, 1, 3 (n = 36) and 2 (three of n = 12)
def window(bt, i):
    if bt == 0:
        return math.sin(math.pi / 36 * (i + 0.5))
    if bt == 1:
        if i < 18:
            return math.sin(math.pi / 36 * (i + 0.5))
        if i < 24:
            return 1.0
        if i < 30:
            return math.sin(math.pi / 12 * (i - 18 + 0.5))
        return 0.0
    if bt == 3:
        if i < 6:
            return 0.0
        if i < 12:
            return math.sin(math.pi / 12 * (i - 6 + 0.5))
        if i < 18:
            return 1.0
        return math.sin(math.pi / 36 * (i + 0.5))
    return math.sin(math.pi / 12 * (i + 0.5))   # short, i < 12


imdct36 = [[[q(window(bt, i) * math.cos(math.pi / 72 * (2 * i + 1 + 18) * (2 * k + 1)), 30)
             for k in range(18)] for i in range(36)] for bt in (0, 1, 3)]
imdct12 = [[q(window(2, i) * math.cos(math.pi / 24 * (2 * i + 1 + 6) * (2 * k + 1)), 30)
            for k in range(6)] for i in range(12)]

# polyphase synthesis (ISO 11172-3 2.4.3.2.2.2, figure A.2): N[i][k] = cos((16+i)(2k+1) pi/64)
synth_n = [[q(math.cos((16 + i) * (2 * k + 1) * math.pi / 64), 30) for k in range(32)] for i in range(64)]
# the window D[i], i < 512: computed from the standard's prototype? No: table B.3 lists it; it is
# read from PDMP3 below.
dsrc = src[src.index("g_synth_dtbl[512]"):]
dsrc = dsrc[dsrc.index("{") + 1:dsrc.index("}")]
D = [float(x.rstrip("f")) for x in re.findall(r"-?\d+\.\d+(?:e-?\d+)?f?", dsrc)]
assert len(D) == 512, len(D)
synth_d = [q(x, 30) for x in D]


def arr(name, ctype, vals, per=12):
    lines = []
    for i in range(0, len(vals), per):
        lines.append("    " + ", ".join(str(v) for v in vals[i:i + per]) + ",")
    return "static const %s %s[%d] = {\n%s\n};\n" % (ctype, name, len(vals), "\n".join(lines))


o = []
o.append("/* Generated by tools/mp3tables.py: the tables of src/media/mp3.c (see that tool for\n"
         " * where the facts come from). Do not edit. */\n#pragma once\n#include \"types.h\"\n")
offs, flat = {}, []
for num in sorted(trees):
    offs[num] = len(flat) // 2
    for a, b in trees[num]:
        flat += [a + (0 if a < 0 else offs[num]), b + (0 if b < 0 else offs[num])]
o.append("/* Huffman trees: pairs (child for a 0 bit, child for a 1 bit); >= 0 a node, < 0 -(value+1) */")
o.append(arr("mp3_tree", "int16_t", flat, 16))
roots = [offs[TREE_OF[n]] if TREE_OF[n] is not None else -1 for n in range(32)]
o.append("/* table_select -> root node (-1: the table of zeros), and its linbits */")
o.append(arr("mp3_root", "int16_t", roots, 16))
o.append(arr("mp3_linbits", "uint8_t", LINBITS, 16))
o.append("#define MP3_COUNT1_A %d\n#define MP3_COUNT1_B %d\n" % (offs[32], offs[33]))
o.append("/* band widths, rows: 11.025/12, 8, 22.05, 24, 16, 44.1, 48, 32 kHz */")
o.append(arr("mp3_scf_long", "uint8_t", sum(scf_long, []), 23))
o.append(arr("mp3_scf_short", "uint8_t", sum(scf_short, []), 40))
o.append(arr("mp3_scf_mixed", "uint8_t", sum(scf_mixed, []), 40))
o.append("/* MPEG-2 scale factor partitions: [block kind][4 + group*4] */")
o.append(arr("mp3_partitions", "uint8_t", sum(partitions, []), 28))
o.append("/* n^(4/3), Q13 */")
o.append(arr("mp3_pow43", "uint32_t", pow43, 10))
o.append(arr("mp3_frac", "int32_t", frac))
o.append(arr("mp3_cs", "int32_t", cs, 8))
o.append(arr("mp3_ca", "int32_t", ca, 8))
o.append(arr("mp3_is1", "int32_t", sum(map(list, is1), []), 14))
o.append(arr("mp3_is2", "int32_t", sum(is2, []), 11))
o.append("/* windowed IMDCT, Q30: [block type 0, 1, 3][i < 36][k < 18] and short [i < 12][k < 6] */")
o.append(arr("mp3_imdct36", "int32_t", sum(sum(imdct36, []), []), 9))
o.append(arr("mp3_imdct12", "int32_t", sum(imdct12, []), 6))
o.append("/* synthesis: matrixing N[64][32] and window D[512], Q30 */")
o.append(arr("mp3_synth_n", "int32_t", sum(synth_n, []), 8))
o.append(arr("mp3_synth_d", "int32_t", synth_d, 8))
open(out, "w").write("\n".join(o))
print(out, "trees", len(flat) // 2, "nodes")
