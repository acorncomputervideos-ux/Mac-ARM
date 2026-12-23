"""Jukebox's resources (original): its menus, window, dialogs and icons.
Run by tools/mkapp.py, which gives it `rf` (a ResourceFork) and `r` (the
resource helpers from tools/mkrom.py)."""
import struct

import icons

TYPE, CREATOR = b"APPL", b"NfJb"
NAME = "Jukebox"

VISUALS = ["Spectrum", "Oscilloscope", "Swirl", "Plasma", "Starfield"]   # as visuals.c numbers them


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Jukebox…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "File", ["Add to Library…/O", "Look for New Music", "-",
                                                  "New Playlist/N", "Rename Playlist…", "Delete Playlist", "-",
                                                  "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V", "Clear",
                                                  "(Select All/A"]))
    rf.add(b"MENU", 131, r.menu_res(131, "Controls", ["Play/P", "Next Song/]", "Previous Song/[", "-",
                                                      "Shuffle", "Repeat Off", "Repeat All", "Repeat One", "-",
                                                      "Volume Up/U", "Volume Down/D"]))
    rf.add(b"MENU", 132, r.menu_res(132, "Radio", ["Find Stations…/K", "Add Station by Address…/L", "Add to My Stations",
                                                   "Remove Station", "-", "Search by Name", "Search by Genre"]))
    rf.add(b"MENU", 133, r.menu_res(133, "Visuals", ["Show Visuals/T", "Full Screen/F", "-"] + VISUALS))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130, 131, 132, 133]))
    rf.add(b"WIND", 128, r.wind_res(60, 40, 580, 860, 8, "Jukebox"))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (110, 300, 130, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 100, 384),
         "Jukebox 1.0, a native Ninefold application: your MP3 and WAV music, playlists, "
         "internet radio and visuals that move with the sound. Original code, in apps/jukebox."),
        (r.ICON | r.DISABLED, (10, 20, 42, 52), 128),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(142, 400, 128))
    rf.add(b"DITL", 129, r.ditl_res([
        (r.BUTTON, (100, 310, 120, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 90, 384), "^0"),
    ]))
    rf.add(b"ALRT", 129, r.alrt_res(132, 400, 129))
    # a line of text: 1 OK, 2 Cancel, 3 the question (^0), 4 the answer
    rf.add(b"DITL", 130, r.ditl_res([
        (r.BUTTON, (82, 330, 102, 400), "OK"),
        (r.BUTTON, (82, 244, 102, 314), "Cancel"),
        (r.STATTEXT | r.DISABLED, (12, 16, 44, 404), "^0"),
        (r.EDITTEXT, (50, 19, 66, 401), ""),
    ]))
    rf.add(b"DLOG", 130, r.dlog_res(114, 420, 1, "", 130, visible=False))
    # SIZE -1: isHighLevelEventAware; 8 MB (the library, sound and the visuals' pictures), 6 MB at least
    rf.add(b"SIZE", -1, struct.pack(">HII", 0x0040, 8 * 1024 * 1024, 6 * 1024 * 1024))
    rf.add(b"vers", 1, bytes([1, 0x00, 0x80, 0, 0, 0]) + r.pstr("1.0") + r.pstr("1.0, a native Ninefold application"))
    # the bundle: the application (local ID 0), MP3 files (1) and its library (2)
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhhhhhh", b"ICN#", 2, 0, 128, 1, 129, 2, 129) +
           struct.pack(">4shhhhhhh", b"FREF", 2, 0, 128, 1, 129, 2, 130))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(b"FREF", 129, b"MPG3" + struct.pack(">h", 1) + b"\0")
    rf.add(b"FREF", 130, b"Jlib" + struct.pack(">h", 2) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Jukebox, a native Ninefold application"))
    icons.add_family(rf, 128, icons.jukebox_app())
    icons.add_family(rf, 129, icons.mp3_doc())
