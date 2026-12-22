# Web Browser

Ninefold has a small web browser, **Web Browser** (since 0.49; version 2.0
came with 0.83). Its icon is on the
desktop, above the Bin. The program is `Applications/Web Browser` on the
card.

![Web Browser's start page, in QEMU](media/ninefold-browser-home.png)

**This is not a port.** Web Browser is new code written for Ninefold
(`apps/browser`). It is a native Ninefold application like Sketch, Notes
and Sonar ([NATIVE.md](NATIVE.md)). No browser engine, library or Apple
code is in it. It follows public specifications:

- RFC 3986 for URLs: parsing, resolving relative links and dot segments.
- RFC 9112 for HTTP/1.1 messages: status line, headers, chunked bodies.
- The WHATWG HTML Living Standard for the elements and character
  references it handles.

The character-set tables (Windows-1252 and the Unicode to Mac Roman map)
were generated from Python's codecs.

## What it does

- **Pages over HTTP and HTTPS** ([TLS.md](TLS.md); TLS 1.3 only).
  - It speaks HTTP/1.1, reads chunked and plain bodies, and follows up to
    eight redirections.
  - A padlock stands in the address bar for a page that came securely.
    A secure page's pictures are fetched securely too.
  - Text that isn't HTML is shown as it is. A picture's address shows the
    picture. For anything else it offers to save the file.
- **Pictures:** JPEG, PNG, GIF (moving ones move) and BMP, up to three
  fetched at a time while you read. The page keeps their places, and what
  you were reading stays put as they arrive. A picture too wide is made to
  fit. *Go > Show Pictures* turns them off.
- **HTML layout.** Its own engine lays out pages in Ninefold's smooth fonts.
  - Tables are real grids: column widths from their contents and from
    `width`, cells over several columns or rows, alignment, borders,
    backgrounds, and tables inside tables (eight deep).
  - Colours and alignment from the HTML and from `style` attributes. Text
    that would be too close to its background to read is made black or
    white.
  - Headings, paragraphs, lists, bold, italic, underline and typewriter
    text, `<font>`, `<pre>`, block quotes and rules.
  - Links, anchors (`#name`, `id`) and `<base>`. The address of the link
    under the pointer is in the status bar.
- **Bookmarks.** Command-D keeps the page in the Bookmarks menu.
  *Show All Bookmarks* lists them, with a link to remove each. They are in
  `ninefold/Preferences/Web Browser`.
- **Find** (Command-F, Command-G). The words are typed in the status bar;
  capitals don't matter, and it finds across line ends.
- **Copy.** Drag over text to select it, or double-click a word.
  Cut, Copy and Paste work in the address bar and in forms.
- **Saving.** Files and pictures are saved where you choose, with progress
  in the status bar. *Save Page As* keeps a page's HTML.
- **Control-click** (or the right button) on a link or a picture opens it,
  copies its address or downloads it.
- **Text encoding.** It reads UTF-8, ISO 8859-1 / Windows-1252 and Mac
  Roman, from the HTTP header, `<meta charset>`, or by looking at the
  bytes. It shows them in Mac Roman, the character set of Ninefold's
  fonts. Characters Mac Roman doesn't have become `?`.
- **Forms.** It supports text and password fields, pop-up menus, check
  boxes, radio buttons, hidden fields and submit buttons, sent by GET or POST
  (`application/x-www-form-urlencoded`, UTF-8).
- **Moving around.**
  - Buttons: Back, Forward, Reload/Stop and Home.
  - An address bar. Words that aren't an address are searched with
    FrogFind.
  - A scroll bar, plus the arrow keys, Page Up/Down, Home and End.
  - Tab moves to the address bar, or to a form's next field. Escape stops
    what is loading.
- **Local files.**
  - *File > Open File…* reads an HTML or text file.
  - The Finder opens `.html` and `.htm` files with the browser.
  - Links between files in the same folder work. The sample card has two
    such pages, in `Web Pages`.
- **Window.** It can be resized and zoomed. The page is laid out again for
  the new width, and form fields keep what was typed in them.

![A local page with styles, a list, a table and preformatted text](media/ninefold-browser-page.png)

## What it doesn't do (yet)

- **No JavaScript, and no style sheets** apart from `style` attributes.
  Many modern sites open but show little without them. These links on the
  start page suit it better:
  - [FrogFind](http://frogfind.com/) turns search results and modern
    pages into simple HTML.
  - [68k.news](http://68k.news/) has headlines.
  - [info.cern.ch](http://info.cern.ch/) is the first web site.

  These are third-party sites, not part of Ninefold.
- **HTTPS only with TLS 1.3.** Sites that have only TLS 1.2 are refused
  with a message.
- **No cookies** (so no signing in to sites), WebP, SVG or proxy settings.
- **One page at a time**, up to 2 MB of HTML and 300 pictures of up to
  6 MB each.

## How it is built

| File | What |
|------|------|
| `apps/browser/core.c`, `core.h` | URLs, HTTP heads and chunked bodies, character sets and references, HTML layout into positioned runs, hit testing. Has no Ninefold calls, so it is tested on the host. |
| `apps/browser/fetch.h` | Fetching one thing from a server, a step at a time: page, pictures and saved files each have their own. Tested on the host against real servers. |
| `apps/browser/browser.c` | The application: window, toolbar, scroll bar, drawing with QuickDraw, pictures, bookmarks, finding, selecting, saving, history, forms, files and Apple events. |
| `apps/browser/resources.py` | Menus, window, About box, `SIZE`, icons, and the start page (`'TEXT'` 128). |
| `tools/icons.py` `web_browser_app` | The icon: a globe and a page. It is drawn as the app's own icon and as ROM family 9010 for the desktop. |

The layout keeps the page's runs: words, rules, bullets and form boxes,
each with a position, a style and an optional link. Drawing, scrolling
and clicking only read those runs. Ninefold's fonts are used as four
families:

- the Ninefold Book serif for body text;
- Sans for buttons and fields;
- Mono for typewriter text;
- Grotesque for headings.

Sizes run from 9 to 24 points (Mono stops at 14).

Fetching runs a step at a time from the event loop:
`DNS → connect → send → head → body`, with time limits. The window stays
responsive while things load, and Stop works. The page is painted off the
screen and copied to the window, so it doesn't flicker. Pictures are
decoded by the toolbox (`NFOpenPictureData`, `NFShowPicture`) and kept
from page to page until their memory is needed.

## Tests

- `make test` runs `tests/host/test_browser.c` (3,214 checks, under
  AddressSanitizer and UBSan). It covers:
  - every example in RFC 3986 §5.4;
  - HTTP heads and chunked bodies, including damaged ones;
  - layout: wrapping, styles, whitespace and `<pre>`, lists, tables,
    anchors, forms and character sets;
  - tables, colours, pictures' places, menus, finding and copying;
  - 3,000 rounds of fuzzing with small buffers.
- `tests/host/test_fetch.py` runs the fetcher against 27 local servers, good
  and bad: cut off, slow, going round in circles, not secure, not web servers.
- **Checked in QEMU:**
  - the desktop icon starts the browser, and the start page draws;
  - links, Back and Forward work;
  - the address bar and the start page's search form build the right
    FrogFind address;
  - the sample card's local pages open from the Finder, and links
    between them work;
  - the scroll bar works;
  - resizing the window, Save Page As, and pictures in local pages work;
  - with a pretend network in place of the real one (not in the repository):
    tables, colours, pictures, GIFs that move, Find, bookmarks, pop-ups,
    selecting and copying, a form, a download, and pages that are missing or
    have moved.

  **Not checked yet:** the Control-click menu, and version 2.0 on a real
  network.

  QEMU's Raspberry Pi machine has no network device Ninefold can drive,
  so there the browser shows its "Not connected" page.
- **On a real Pi 400** (0.49.1): pages load over Ethernet, reported by
  the project's owner.
