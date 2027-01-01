"""Magpie's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfMp"
NAME = "Magpie"
TAU = 2 * math.pi


def done(t):                                    # two soft notes, going up
    return 0.3 * sum(min((t - s) / 0.004, 1) * math.exp(-(t - s) / 0.22) * (math.sin(TAU * f * t) + 0.3 * math.sin(TAU * 2 * f * t))
                     for s, f in ((0, 587.33), (0.13, 880.0)) if t >= s)


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.3",
                    "Fetches files that many people share, a piece from each, and passes the pieces on (BitTorrent).",
                    [("File", ["Open Torrent…/O", "Add Link…/L", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "Paste/V"]),
                     ("Torrent", ["Pause/P", "Remove from List", "-", "Check Its Files", "Copy Its Link", "-", "Pause All", "Resume All", "-", "Open/D", "Show the Downloads Folder"]),
                     ("Limits", ["(Fetch at most", "As fast as it goes", "2 MB a second", "1 MB a second", "500 KB a second", "200 KB a second", "50 KB a second",
                                 "(Give at most", "As fast as it goes", "1 MB a second", "500 KB a second", "200 KB a second", "100 KB a second", "20 KB a second",
                                 "(Stop giving when as much is given as", "Its size", "Twice its size", "Three times its size", "Never stop", "-",
                                 "Find People without Trackers"])],
                    icons.magpie_app(), (780, 540), 40960, snds=[(300, done, 0.9)],
                    docs=[(b"NfTR", icons.torrent_doc())])
