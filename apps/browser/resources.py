"""Web Browser's resources (original): its menus, window, About box, icons
and start page. Run by tools/mkapp.py, which gives it `rf` (a
ResourceFork) and `r` (the resource helpers from tools/mkrom.py)."""
import struct

import icons

TYPE, CREATOR = b"APPL", b"NfWb"
NAME = "Web Browser"

# The start page (about:home), shown at launch and by Go > Home. Plain
# HTML, stored in Mac Roman; the links are to third-party sites that serve
# pages over plain HTTP.
HOME = """<html><head><title>Welcome to Ninefold</title></head><body>
<h1>Welcome to the Web</h1>
<p>This is <b>Web Browser</b>, a small browser written for Ninefold. It
reads HTML over plain <tt>http://</tt> and lays the page out as text, with
headings, lists, links, tables and simple forms.</p>

<h3>Places to start</h3>
<ul>
<li><a href="http://frogfind.com/">FrogFind</a> &mdash; a search engine
that turns modern pages into simple ones that this browser can read.</li>
<li><a href="http://68k.news/">68k.news</a> &mdash; headlines from around
the world, in plain HTML.</li>
<li><a href="http://info.cern.ch/">info.cern.ch</a> &mdash; the first web
site, at CERN, where the Web began.</li>
</ul>

<form action="http://frogfind.com/" method="get">
<p>Search the Web: <input type="text" name="q" size="30">
<input type="submit" value="Search"></p>
</form>

<h3>Tips</h3>
<ul>
<li>Type an address in the field at the top and press Return. Words that
are not an address are searched with FrogFind.</li>
<li>Press Tab to get to the address field; Escape stops loading.</li>
<li>Use <b>Open File&hellip;</b> in the File menu to read an HTML or text
file on your disks.</li>
</ul>

<h3>What it can't do yet</h3>
<p>There is no secure <tt>https://</tt> (Ninefold has no TLS yet), no
JavaScript, no style sheets and no pictures: images show their
description in brackets instead. Most modern sites need HTTPS, so FrogFind
is the best way in.</p>

<hr>
<p><small>Web Browser 1.0 &mdash; original code, in apps/browser. The
sites linked above belong to their owners.</small></p>
</body></html>
"""


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Web Browser…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "File", ["Open Location…/L", "Open File…/O", "-",
                                                  "Close/W", "-", "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C",
                                                  "(Paste/V", "(Clear"]))
    rf.add(b"MENU", 131, r.menu_res(131, "Go", ["Back/[", "Forward/]", "-", "Reload/R",
                                                "Stop/.", "-", "Home", "-",
                                                "Bookmark This Page", "Bookmarks/B"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130, 131]))
    # zoomDocProc (8): a grow box and a zoom box
    rf.add(b"WIND", 128, r.wind_res(44, 10, 758, 1014, 8, "Web Browser"))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (110, 300, 130, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 100, 384),
         "Web Browser 1.0, a native Ninefold application. It reads HTML "
         "over plain HTTP (no HTTPS, scripts or pictures yet). Original "
         "code, in apps/browser."),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(142, 400, 128))
    # isHighLevelEventAware; the page buffers are static, so the heap is
    # only for the Toolbox's own use
    rf.add(b"SIZE", -1, struct.pack(">HII", 0x0040, 1024 * 1024, 512 * 1024))
    rf.add(b"vers", 1, bytes([1, 0, 0x80, 0, 0, 0]) + r.pstr("1.0") +
           r.pstr("1.0, a native Ninefold application"))
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhh", b"ICN#", 0, 0, 128) +
           struct.pack(">4shhh", b"FREF", 0, 0, 128))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Web Browser, a native Ninefold application"))
    rf.add(b"TEXT", 128, HOME.encode("mac_roman"))
    icons.add_family(rf, 128, icons.web_browser_app())

