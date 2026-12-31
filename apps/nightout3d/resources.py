"""Edwin's Night Out 3D's resources (original); tools/mkapp.py runs it. The
sounds and the band are Edwin's Night Out's: it is the same night."""
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "nightout")
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
import wordmark  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfE3"
NAME = "Edwin's Night Out 3D"


def _load(name, path):
    s = importlib.util.spec_from_file_location(name, path)
    m = importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    return m


def resources(rf, r):
    rf.add(b"NfNm", 128, wordmark.nightout3d())
    levels = _load("levels3d", os.path.join(HERE, "levels.py"))
    first = _load("nightout_resources", os.path.join(OUT, "resources.py"))
    music = _load("nightout_music", os.path.join(OUT, "music.py"))
    appres.standard(rf, r, NAME, CREATOR, "1.1",
                    "The magpie has the bell again, and this time the town has a front, a back and two sides. Ten places to go, all the way round.",
                    [("Game", ["Title", "Where To?", "Begin Again/R", "-", "Pause", "How to Play\u2026", "Forget Everything", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Full Screen/F", "-", "Music/M", "Sounds", "-", "Santa Hat", "-", "Use the 3D Chip"])],
                    icons.nightout3d_app(), (800, 520), 14336, snds=first.snds())
    rf.add(b"Nf3l", 128, levels.blob())
    for k, b in enumerate(music.all_blobs()):
        rf.add(b"NfTm", 129 + k, b)
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (120, 300, 140, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 114, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(152, 400, 129))
