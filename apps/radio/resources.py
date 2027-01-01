"""Ninefold Radio's resources (original); tools/mkapp.py runs it."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfRa"
NAME = "Ninefold Radio"
# in the order of radio.c's `reels`
SOUND = ("kettle", "lastbus", "mindcat", "tiles", "seven", "slowboat", "bleep", "skirting", "closing", "newsbed", "jolly", "smooth", "sailing", "creak", "ident1", "ident2", "newsting")
RECORDS = ["Kettle On", "Last Bus to Cowdenbeath", "Mind the Cat", "Nine Coloured Tiles", "Defragmentation", "A Slow Boat to the Bin", "Bleep", "One Step Behind the Fridge", "Closing Time at the Finder"]


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.2",
                    "Records, adverts, and news of what has been happening on your computer, which never leaves it. Everybody in it is made up.",
                    [("File", ["Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Radio", ["On/P", "Next/N", "The News/R", "-", "Louder/=", "Quieter/-", "-", "Play When It Opens"]),
                     ("Records", RECORDS)],
                    icons.radio_app(), (960, 600), 24576)
    for i, n in enumerate(SOUND):
        with open(os.path.join(HERE, "audio", n + ".mp3"), "rb") as f:
            rf.add(b"NfMu", 128 + i, f.read())
    with open(os.path.join(HERE, "audio", "voice.bin"), "rb") as f:
        rf.add(b"NfVo", 128, f.read())
