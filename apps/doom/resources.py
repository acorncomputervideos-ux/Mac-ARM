"""Ninefold Doom's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfDm"
NAME = "Ninefold Doom"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0", "The game's engine is id Software's, by way of Chocolate Doom and doomgeneric, "
                    "and under the GNU GPL version 2, as is this program: see Doom Files.",
                    [("Game", ["Add a Game…/O", "-", "Whole Screen/F", "The Mouse Turns", "-", "Keys…", "-", "Quit/Q"])],
                    icons.doom_app(), (640, 480), 30720, top=60)
    # the shared About box says that everything is ours, which isn't so here
    rf.resources = [x for x in rf.resources if (x.type, x.id) != (b"DITL", 128)]
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (120, 300, 140, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 114, 384),
         "Ninefold Doom 1.0. Doom's engine by id Software, by way of Chocolate Doom and doomgeneric; this port to Ninefold by Indigo Computers. "
         "Free software under the GNU GPL version 2, without any warranty: see Doom Files, in Applications."),
        (r.ICON | r.DISABLED, (10, 20, 42, 52), 128)]))
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (120, 300, 140, 380), "OK"),
                                     (r.STATTEXT | r.DISABLED, (10, 24, 114, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(152, 400, 129))
