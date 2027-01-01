"""Party Line's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfPL"
NAME = "Party Line"


def called(t):                                  # two short notes going up, as from a small bell
    def ding(u, f):
        return 0 if u < 0 else _env(u, 0.003, 0.13) * (0.6 * math.sin(2 * math.pi * f * u) + 0.2 * math.sin(2 * math.pi * f * 2.76 * u))
    return ding(t, 880) + ding(t - 0.11, 1174.7)


def knock(t):                                   # knuckles on a door, twice
    def tap(u):
        return 0 if u < 0 else _env(u, 0.001, 0.035) * (0.8 * math.sin(2 * math.pi * 210 * u) + 0.4 * math.sin(2 * math.pi * 530 * u) + 0.25 * _noise())
    return tap(t) + tap(t - 0.15)


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "2.2",
                    "Internet Relay Chat: rooms full of people, on as many as six networks at once.",
                    [("File", ["Networks…/;", "Connect/K", "Disconnect", "-", "Save Conversation…/S", "-", "Preferences…", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V", "Select All/A", "-", "Find/F", "Find Again/G"]),
                     ("Room", ["Join a Room/J", "Room List/L", "Leave This Room/W", "-", "Come Here Every Time", "-", "Next Room/]", "Previous Room/[", "Next With News/N", "-", "Clear", "-", "Quiet Here", "For You/Y", "Friends/R"]),
                     ("Person", ["Chat Alone/T", "Who Is", "How Far Away", "-", "Don't Hear", "-", "Make an Operator", "Let Speak", "Put Out", "Ban", "-", "A Friend"]),
                     ("Words", ["Bold/B", "Italic/I", "Underline/U", "-", "Red", "Orange", "Green", "Blue", "Purple", "-", "Plain"])],
                    icons.partyline_app(), (940, 650), 27648, snds=[(201, called, 0.5), (202, knock, 0.35)])
    rf.add(b"DITL", 130, r.ditl_res([(r.BUTTON, (70, 286, 90, 380), "Remove"), (r.BUTTON, (70, 190, 90, 270), "Cancel"),
                                     (r.STATTEXT | r.DISABLED, (10, 74, 60, 384), "This network will be forgotten, with its password and its rooms.")]))
    rf.add(b"ALRT", 130, r.alrt_res(102, 400, 130))
