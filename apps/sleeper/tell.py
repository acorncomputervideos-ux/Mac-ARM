#!/usr/bin/env python3
"""Packs apps/sleeper/story.txt for play.h (original; docs/SLEEPER.md), with
the reader of the first case (apps/tessel/story.py).
    python3 apps/sleeper/tell.py OUT.bin     and says what it found"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import paint    # noqa: E402  (which knows the way to the first case's tools)
import story    # noqa: E402

MUSIC = "none street club rails snow night finale title bells hunt box".split()       # as band.py has them
SOUNDS = "click chime tap phone type glass whistle note bell bong lever".split()      # as resources.py has them


def pack():
    story.MUSIC, story.SOUNDS, story.FLAGS10 = MUSIC, SOUNDS, []
    st = story.Story(open(os.path.join(HERE, "story.txt"), encoding="ascii").read(), paint.PICTURES, paint.PROPS)
    assert [a for a, _ in st.items] == paint.ITEMS and [a[0] for a in st.speakers] == ["t"] + paint.FIGURES[3:] + ["tam", "voice"]
    story.fits(st)
    return st


if __name__ == "__main__":
    st = pack()
    b = st.blob()
    if len(sys.argv) > 1:
        open(sys.argv[1], "wb").write(b)
    print("%d rooms, %d scripts, %d flags, %d strings (longest %d), %d bytes" % (len(st.roomheads), len(st.scripts), len(st.flags), len(st.stroff), max(len(s) for s in st.strings), len(b)))
