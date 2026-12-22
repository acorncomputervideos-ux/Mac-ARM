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
shows pages with their pictures, tables, style sheets, lists, links and
forms, over <tt>http://</tt> and secure <tt>https://</tt> connections.</p>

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
are not an address are searched with FrogFind. Places you have been fill
themselves in as you type.</li>
<li>Press Tab to get to the address field; Escape stops loading.</li>
<li><b>Command-D</b> keeps the page in the Bookmarks menu, and
<b>Command-F</b> finds words on it.</li>
<li><b>Command-T</b> opens another tab. Hold Command and click a link to
open it in a tab behind this page, to read next.</li>
<li>The View menu makes the text larger, and <b>History</b> in the Go menu
lists where you have been.</li>
<li>Drag over words to select them, then Copy. Hold Control and click a
link or a picture to copy its address or download it.</li>
<li>Use <b>Open File&hellip;</b> in the File menu to read an HTML or text
file on your disks.</li>
</ul>

<h3>What it can't do yet</h3>
<p>There is no JavaScript. Many modern sites are blank or odd without it,
style sheets are followed only as far as this page layout goes, and secure sites must
speak TLS 1.3, so FrogFind is still the best way in.</p>

<hr>
<p><small>Web Browser 2.1 &mdash; original code, in apps/browser. The
sites linked above belong to their owners.</small></p>
</body></html>
"""


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Web Browser…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "File", ["New Tab/T", "Open Location…/L", "Open File…/O", "-",
                                                  "Save Page As…/S", "-", "Close/W", "-", "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C",
                                                  "Paste/V", "Clear", "Select All/A", "-",
                                                  "Find…/F", "Find Again/G"]))
    rf.add(b"MENU", 131, r.menu_res(131, "Go", ["Back/[", "Forward/]", "-", "Reload/R",
                                                "Stop/.", "-", "Home", "Use This Page as Home", "-",
                                                "History/Y", "-", "Next Tab"]))
    rf.add(b"MENU", 133, r.menu_res(133, "View", ["Larger Text/+", "Smaller Text/-", "Normal Text", "-", "Show Pictures",
                                                  "Use Style Sheets", "-", "View Source/U"]))
    rf.add(b"MENU", 132, r.menu_res(132, "Bookmarks", ["Add Bookmark/D", "Show All Bookmarks/B"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130, 133, 131, 132]))
    # zoomDocProc (8): a grow box and a zoom box
    rf.add(b"WIND", 128, r.wind_res(44, 10, 758, 1014, 8, "Web Browser"))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (110, 300, 130, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 100, 384),
         "Web Browser 2.1, a native Ninefold application. It shows web "
         "pages with their pictures and style sheets over http and https, "
         "without scripts. Original code, in apps/browser."),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(142, 400, 128))
    # isHighLevelEventAware; the page buffers are static: the heap is for
    # the window's picture and the picture files on their way
    rf.add(b"SIZE", -1, struct.pack(">HII", 0x0040, 12 * 1024 * 1024, 5 * 1024 * 1024))
    rf.add(b"vers", 1, bytes([2, 0x10, 0x80, 0, 0, 0]) + r.pstr("2.1") +
           r.pstr("2.1, a native Ninefold application"))
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhh", b"ICN#", 0, 0, 128) +
           struct.pack(">4shhh", b"FREF", 0, 0, 128))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Web Browser, a native Ninefold application"))
    rf.add(b"TEXT", 128, HOME.encode("mac_roman"))
    icons.add_family(rf, 128, icons.web_browser_app())
