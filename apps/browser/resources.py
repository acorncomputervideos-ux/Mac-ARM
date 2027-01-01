"""Ninefold Navigator's resources (original): its menus, window, About box, icons
and start page. Run by tools/mkapp.py, which gives it `rf` (a
ResourceFork) and `r` (the resource helpers from tools/mkrom.py)."""
import os
import struct

import icons

TYPE, CREATOR = b"APPL", b"NfWb"
NAME = "Ninefold Navigator"

ART = os.path.join(os.path.dirname(os.path.abspath(icons.__file__)), "..", "art", "browser")

# The start page's places: third-party sites that are mostly words, so they
# come quickly and look right.
PLACES = [
    ("frog", "http://frogfind.com/", "FrogFind", "Search, and simpler pages"),
    ("news", "http://68k.news/", "68k.news", "Headlines from around the world"),
    ("volume", "https://en.wikipedia.org/", "Wikipedia", "The encyclopedia anyone can edit"),
    ("compass", "http://wiby.me/", "Wiby", "Finds small, old-fashioned pages"),
    ("radio", "https://text.npr.org/", "NPR in text", "American radio news to read"),
    ("shelf", "https://www.gutenberg.org/", "Gutenberg", "Free books by the thousand"),
    ("disk", "http://textfiles.com/", "textfiles.com", "What people wrote in the BBS days"),
    ("first", "http://info.cern.ch/", "info.cern.ch", "The very first web site"),
]

TIPS = [
    "Type an address at the top and press Return. Words that are not an address are searched for on the Web. <b>Preferences</b>, in the Edit menu, chooses the search engine.",
    "Places you have been fill themselves in as you type.",
    "Click the star at the top, or press <b>Command-D</b>, to keep a page in your bookmarks.",
    "<b>Command-T</b> opens another tab. Hold Command and click a link to open it in a tab behind this page, to read next.",
    "<b>Command-F</b> lights up every place a word is on the page as you type it; Return goes to the next, Shift-Return to the one before.",
    "The View menu makes the text larger or smaller.",
    "Drag over words to select them, then choose Copy.",
    "Hold Control and click a link or a picture to copy its address or download it.",
    "When a page is an article, a <b>Reader</b> button appears by its address: one click for just the words, in big type on quiet paper.",
    "<b>Downloads</b>, in the Go menu, lists the files you have fetched, opens them, and tries again with those that didn't come.",
    "Closed a tab too soon? <b>Reopen Closed Tab</b> is in the File menu.",
    "A <b>private tab</b> (Command-N) leaves nothing in the History, and forgets its cookies when you close it.",
    "<b>Pick Up Where You Left Off</b>, in the Go menu, opens the pages you had last time.",
    "Press Tab to get to the address field, and Escape to stop a page that is loading.",
    "<b>Open File&hellip;</b> in the File menu reads an HTML or text file on your disks.",
    "<b>Use This Page as Home</b>, in the Go menu, makes any page the one you start with.",
    "The space bar goes down a page.",
    "What you search for at Google is looked up with your own search engine, because Google's results don't always open here. <b>Preferences</b> can turn that off.",
    "<b>Preferences&hellip;</b> in the Edit menu has your home page, the search engine, cookies and more.",
    "<b>View Source</b> shows how a page is written.",
]


def tile(i):
    pic, url, name, what = PLACES[i]
    return ('<td width="25%%" class=tile bgcolor="#ffffff" align=center><a href="%s"><img src="about:picture/%s" width=48 height=48 '
            'alt=""></a><br><a class=name href="%s"><b>%s</b></a><br><small>%s</small>' % (url, pic, url, name, what))


# The start page (about:home), stored in Mac Roman. browser.c fills in the
# parts in percent signs (start_part).
HOME = """<html><head><title>Start Page</title><style>
body { background: #e8ebf5; color: #2a2e48; font-family: sans-serif }
.all { width: 860px; margin: 6px auto }
h1 { font-size: 24px; margin: 10px 0 2px 0; color: #2c2a6a }
h3 { font-size: 14px; margin: 0; color: #2c2a6a }
a { color: #2848b0; text-decoration: none }
small, .none { color: #5c627c; font-size: 12px }
.tile { border: 1px solid #ccd2e6 }
.box { border: 1px solid #ccd2e6 }
.tip { border: 1px solid #e6d48c }
</style></head><body bgcolor="#e8ebf5"><div class=all>
<img src="about:picture/%BANNER%" width=860 height=150 alt="">
<table width="100%" cellpadding=0><tr>
<td><h1>%HELLO%</h1><small>%DATE%</small>
<td align=right valign=bottom><form action="%ACTION%" method="get">
<img src="about:picture/lens" width=24 height=24 alt=""> <input type="text" name="%FIELD%" size="38">
<input type="submit" value="Search %ENGINE%"></form></table>
<table width="100%" cellpadding=8 cellspacing=6>
<tr>""" + "".join(tile(i) for i in range(4)) + "<tr>" + "".join(tile(i) for i in range(4, 8)) + """</table>
<table width="100%" cellpadding=10 cellspacing=6><tr>
<td width="50%" class=box bgcolor="#ffffff" valign=top><h3>Your bookmarks</h3><table cellpadding=2>%MARKS%</table>
<td width="50%" class=box bgcolor="#ffffff" valign=top><h3>Pages you read lately</h3><table cellpadding=2>%AGAIN%%PAST%</table>
</table>
<table width="100%" cellpadding=8 cellspacing=6><tr>
<td class=tip bgcolor="#fff8dc"><table width="100%" cellpadding=0><tr><td width=32><img src="about:picture/bulb" width=24 height=24 alt="">
<td>%TIP%<td width=70 align=right><a href="about:tips">All tips</a></table></table>
<p align=center><small>Ninefold Navigator 4.0.1, original code and pictures. The sites above belong to their owners.</small></p>
</div></body></html>
"""

TIPS_PAGE = """<html><head><title>Tips</title></head><body>
<h1><img src="about:picture/bulb" width=24 height=24 alt=""> Tips</h1>
<ul>""" + "".join("<li>%s</li>\n" % t for t in TIPS) + """</ul>
<h3>What it can't do yet</h3>
<p>JavaScript runs, but the very largest sites may be slow or come out odd. There is
no video, and no sites that draw everything themselves (maps and the like). For those,
<a href="http://frogfind.com/">FrogFind</a> often has a simpler version.</p>
<p><a href="about:home">Back to the start page</a></p></body></html>
"""


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Navigator…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "File", ["New Tab/T", "New Private Tab/N", "Reopen Closed Tab", "-", "Open Location…/L", "Open File…/O", "-",
                                                  "Save Page As…/S", "-", "Print…/P", "-", "Close/W", "-", "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C",
                                                  "Paste/V", "Clear", "Select All/A", "-",
                                                  "Find…/F", "Find Again/G", "-", "Preferences…/;"]))
    rf.add(b"MENU", 131, r.menu_res(131, "Go", ["Back/[", "Forward/]", "-", "Reload/R",
                                                "Stop/.", "-", "Home", "Use This Page as Home", "-",
                                                "History/Y", "Downloads/J", "Pick Up Where You Left Off", "-", "Next Tab"]))
    rf.add(b"MENU", 133, r.menu_res(133, "View", ["Larger Text/+", "Smaller Text/-", "Normal Text", "-", "Show Pictures",
                                                  "Use Style Sheets", "-", "Reader/E", "-", "View Source/U"]))
    rf.add(b"MENU", 132, r.menu_res(132, "Bookmarks", ["Add Bookmark/D", "Show All Bookmarks/B"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130, 133, 131, 132]))
    # zoomDocProc (8): a grow box and a zoom box
    rf.add(b"WIND", 128, r.wind_res(44, 10, 758, 1014, 8, "Ninefold Navigator"))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (110, 300, 130, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 100, 384),
         "Ninefold Navigator 4.0.1, a native Ninefold application. It shows web "
         "pages with their pictures, style sheets and JavaScript over http "
         "and https. Original code, in apps/browser."),
        (r.ICON | r.DISABLED, (10, 20, 42, 52), 128),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(142, 400, 128))
    # Preferences: browser.c's P_ numbers are the items' order here
    menus = [(201, ["FrogFind", "DuckDuckGo", "Wikipedia", "Wiby"]), (202, ["The start page", "Your home page", "An empty page"]),
             (203, ["Small", "Normal", "Large", "Larger", "Largest"]),
             (204, ["Keep them", "Forget them when I quit", "Refuse them"]), (205, ["The home page", "The pages from last time"])]
    for id, items in menus:
        rf.add(b"MENU", id, r.menu_res(id, "", items))
    W, LABEL = 500, 130

    def popup(id, y, title, width):             # its title's width goes in max, its menu in min
        rf.add(b"CNTL", id, r.cntl_res(0, 0, 20, width, 1008, title, 0, True, LABEL, id))
        return r.RESCTRL, (y, 28, y + 20, 28 + width), id

    def group(id, top, bottom, title):
        rf.add(b"CNTL", id, r.cntl_res(0, 0, 20, 20, 160, title))
        return r.RESCTRL | r.DISABLED, (top, 14, bottom, W - 14), id
    rf.add(b"DITL", 129, r.ditl_res([
        (r.BUTTON, (426, W - 94, 446, W - 14), "OK"), (r.BUTTON, (426, W - 188, 446, W - 108), "Cancel"),
        (r.EDITTEXT, (36, 162, 52, W - 32), ""),
        (r.BUTTON, (62, 159, 82, 269), "Use This Page"), (r.BUTTON, (62, 281, 82, 401), "Use Start Page"),
        popup(202, 122, "New tabs show:", 340),
        popup(201, 178, "Search with:", 340),
        (r.CHECKBOX, (204, 156, 222, W - 26), "Also for searches typed at Google"),
        popup(203, 266, "Text size:", 340),
        (r.CHECKBOX, (292, 156, 310, 268), "Show pictures"), (r.CHECKBOX, (292, 270, 310, 374), "Style sheets"),
        popup(204, 354, "Cookies:", 312),
        (r.CHECKBOX, (380, 156, 398, W - 170), "Remember pages"),
        (r.BUTTON, (380, W - 144, 400, W - 28), "Forget Pages"), (r.BUTTON, (354, W - 144, 374, W - 28), "Forget Cookies"),
        (r.CHECKBOX, (292, 376, 310, W - 22), "JavaScript"),
        popup(205, 92, "Begin with:", 340),
        (r.STATTEXT | r.DISABLED, (36, 28, 52, 156), "Home page:"),
        (r.STATTEXT | r.DISABLED, (224, 174, 240, W - 26), "(Google's own results don't always open here.)"),
        group(210, 10, 152, "Home"), group(211, 158, 246, "Search"), group(212, 252, 320, "Pages"), group(213, 326, 412, "Privacy")]))
    rf.add(b"DLOG", 129, r.dlog_res(460, W, 5, "Preferences", 129, visible=False))
    # what a page's scripts say and ask
    for id, n in ((130, 1), (131, 2)):
        rf.add(b"DITL", id, r.ditl_res([(r.BUTTON, (118, 320, 138, 400), "OK")] + [(r.BUTTON, (118, 226, 138, 306), "Cancel")] * (n - 1) + [
            (r.STATTEXT | r.DISABLED, (10, 74, 26, 400), "^1"), (r.STATTEXT | r.DISABLED, (32, 74, 108, 400), "^0")]))
        rf.add(b"ALRT", id, r.alrt_res(150, 420, id))
    rf.add(b"DITL", 132, r.ditl_res([(r.BUTTON, (118, 320, 138, 400), "OK"), (r.BUTTON, (118, 226, 138, 306), "Cancel"), (r.EDITTEXT, (88, 23, 104, 397), ""),
                                     (r.STATTEXT | r.DISABLED, (10, 20, 26, 400), "^1"), (r.STATTEXT | r.DISABLED, (32, 20, 80, 400), "^0")]))
    rf.add(b"DLOG", 132, r.dlog_res(150, 420, 1, "", 132, visible=False))
    # isHighLevelEventAware; the page buffers are static: the heap is for
    # the window's picture and the picture files on their way
    rf.add(b"SIZE", -1, struct.pack(">HII", 0x0040, 52 * 1024 * 1024, 5 * 1024 * 1024))
    rf.add(b"vers", 1, bytes([4, 0x01, 0x80, 0, 0, 0]) + r.pstr("4.0.1") +
           r.pstr("4.0.1, a native Ninefold application"))
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhh", b"ICN#", 0, 0, 128) +
           struct.pack(">4shhh", b"FREF", 0, 0, 128))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Ninefold Navigator, a native Ninefold application"))
    rf.add(b"TEXT", 128, HOME.encode("mac_roman"))
    rf.add(b"TEXT", 129, TIPS_PAGE.encode("mac_roman"))
    rf.add(b"TEXT", 130, "".join(t + "\n" for t in TIPS).encode("mac_roman"))
    for i, f in enumerate(sorted(os.listdir(ART))):     # drawn by tools/browserart.py
        name, kind = os.path.splitext(f)
        if kind in (".png", ".jpg"):
            with open(os.path.join(ART, f), "rb") as g:
                rf.add(b"PNG " if kind == ".png" else b"JPEG", 128 + i, g.read(), name=name)
    icons.add_family(rf, 128, icons.web_browser_app())
