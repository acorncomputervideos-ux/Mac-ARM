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
SOUND = ("kettle", "lastbus", "mindcat", "tiles", "seven", "slowboat", "bleep", "skirting", "closing", "three", "blue", "force", "anchor", "dinner", "newsbed", "jolly", "smooth", "sailing", "creak", "ident1", "ident2", "newsting")
RECORDS = ["Kettle On", "Last Bus to Cowdenbeath", "Mind the Cat", "Nine Coloured Tiles", "Defragmentation", "A Slow Boat to the Bin", "Bleep", "One Step Behind the Fridge", "Closing Time at the Finder"]


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.3",
                    "Five stations on a dial, one of them with news of your own computer, which never leaves it. Everybody in it is made up, except the cat.",
                    [("File", ["Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Radio", ["On/P", "Next/N", "The News/R", "-", "Louder/=", "Quieter/-", "-", "Play When It Opens"]),
                     ("Stations", ["The Small Hours", "Radio Barnacle", "Ninefold Radio", "Gravity", "Edwin FM", "-", "Next Station/]", "Last Station/["]),
                     ("Records", RECORDS)],
                    icons.radio_app(), (960, 600), 24576)
    for i, n in enumerate(SOUND):
        with open(os.path.join(HERE, "audio", n + ".mp3"), "rb") as f:
            rf.add(b"NfMu", 128 + i, f.read())
