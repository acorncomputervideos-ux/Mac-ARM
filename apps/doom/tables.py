"""Works out synth_tables.h (original): python3 apps/doom/tables.py"""
import math
import os


def arr(name, t, v, per=16):
    s = "static const %s %s[%d] = {\n" % (t, name, len(v))
    for i in range(0, len(v), per):
        s += "    " + ", ".join(str(x) for x in v[i:i + per]) + ",\n"
    return s + "};\n"


OUT = "#pragma once\n/* Numbers for synth.h, worked out by apps/doom/tables.py. */\n"
# a quarter of a sine as a loss, 256 steps to a halving; and the way back
OUT += arr("sy_logsin", "uint16_t", [round(-math.log2(math.sin((i + .5) * math.pi / 512)) * 256) for i in range(256)])
OUT += arr("sy_exp", "uint16_t", [round((2 ** (i / 256) - 1) * 1024) for i in range(256)])
# MIDI volumes as a loss in steps of 3/16 dB (40 log10, as General MIDI has it)
OUT += arr("sy_loss", "uint16_t", [511] + [min(511, round(40 * math.log10(127 / v) / 0.1875)) for v in range(1, 128)])
# MIDI notes 120 to 131 in 1/32 semitones, in Hz * 65536
OUT += arr("sy_pitch", "uint32_t", [round(440 * 2 ** ((120 + i / 32 - 69) / 12) * 65536) for i in range(384)], 8)
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "synth_tables.h"), "w").write(OUT)
