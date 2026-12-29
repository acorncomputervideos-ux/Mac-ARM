"""Hellcat's resources (original); tools/mkapp.py runs it. The pictures and
places are what forge/ made (the Makefile runs it first)."""
import importlib.util
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
import pen  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfHc"
NAME = "Hellcat"
MADE = os.path.join(os.environ.get("BUILD", os.path.join(HERE, "..", "..", "build")), "hellcat", "hc")


def _load(name):
    s = importlib.util.spec_from_file_location("hellcat_" + name, os.path.join(HERE, name + ".py"))
    m = sys.modules["hellcat_" + name] = importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    return m


def packed(ext):
    b = open(MADE + "." + ext, "rb").read()
    return struct.pack(">I", len(b)) + zlib.compress(b, 9)


def letters():                                  # each: how wide, then 14 rows, the leftmost dot highest
    out = b""
    for a in pen.font(True):
        out += bytes([a.shape[1]])
        for row in a[:, :, 3]:
            out += struct.pack(">H", sum(1 << (15 - x) for x, v in enumerate(row[:16]) if v))
    return out


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Three o\u2019clock in the morning. Edwin is up, obviously, and somebody has left the cat flap open in the coal cellar. Nine circles down.",
                    [("Game", ["Title", "Begin This Place Again/R", "-", "Pause", "How to Play", "Keys for Two Cats\u2026", "Forget Everything", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Full Screen/F", "-", "Music/M", "Sounds", "-", "Walk Unless Shift Is Held", "Mouse Looks Upside Down", "Turn Faster/=", "Turn Slower/-"])],
                    icons.hellcat_app(), (640, 400), 40960, snds=_load("sounds").snds())
    rf.add(b"HcTx", 128, packed("tex"))
    rf.add(b"HcPc", 128, packed("pic"))
    rf.add(b"HcFt", 128, letters())
    for i in range(11):
        rf.add(b"HcPl", 128 + i, packed(str(i)))
    for k, b in enumerate(_load("music").all_blobs()):
        rf.add(b"NfTm", 129 + k, b)
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (120, 300, 140, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 114, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(152, 400, 129))
