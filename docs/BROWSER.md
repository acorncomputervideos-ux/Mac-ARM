# Web Browser

Ninefold 0.49 has a small web browser, **Web Browser**. Its icon is on the
desktop, above the Bin. The program is `Applications/Web Browser` on the
card.

![Web Browser's start page, in QEMU](media/ninefold-browser-home.png)

**This is not a port.** Web Browser is new code written for Ninefold
(`apps/browser`). It is a native Ninefold application like Sketch, Notes
and Sonar ([NATIVE.md](NATIVE.md)). It uses BearSSL for TLS; page layout
and HTML handling are Ninefold code. It follows public specifications:

- RFC 3986 for URLs: parsing, resolving relative links and dot segments.
- RFC 9112 for HTTP/1.x messages: status line, headers, chunked bodies.
- The WHATWG HTML Living Standard for the elements and character
  references it handles.

The character-set tables (Windows-1252 and the Unicode to Mac Roman map)
were generated from Python's codecs.

## What it does

- **Pages over HTTP and HTTPS.**
  - It sends HTTP/1.0 requests with the network calls (`NetLookup`,
    `NetTCPConnect`, ...; [NETWORK.md](NETWORK.md)).
  - It reads chunked and plain bodies.
  - HTTPS uses BearSSL with TLS 1.2, certificate-chain validation,
    hostname checks and a bundled set of trusted root certificates. It
    requires the Pi 4 / Pi 400 hardware random source and a clock set to
    UTC in Date & Time. It never retries a failed HTTPS request over HTTP.
  - It follows up to eight redirections.
  - Text that isn't HTML (`text/plain`) is shown as it is.
  - JPEG and BMP URLs or image links up to 512 × 384 pixels open in a
    fitted image viewer.
    Embedded `<img>` tags still show their `alt` text; PNG and other
    image formats are not decoded.
- **HTML layout.** Its own engine lays out pages as wrapped text in
  Ninefold's smooth fonts.
  - Text styles: headings, paragraphs, bold, italic, underline and
    typewriter text, `<pre>`, block quotes, centring and horizontal rules.
  - Lists: bulleted, and numbered (with `start`).
  - Tables: shown simply, one row per line, with the cells side by side.
  - Links: blue and underlined, with the address in the status bar while
    the pointer is over one.
  - Anchors (`#name`, `id`) and `<base>`.
  - The page title goes in the window's title bar.
  - Pictures show their `alt` text in brackets.
  - Embedded and inline CSS support simple element, class and ID selectors,
    text color, font family and size, bold, italic, underline, centered
    text, and `display:none`.
  - JavaScript is skipped.
- **Text encoding.** It reads UTF-8, ISO 8859-1 / Windows-1252 and Mac
  Roman, from the HTTP header, `<meta charset>`, or by looking at the
  bytes. It shows them in Mac Roman, the character set of Ninefold's
  fonts. Characters Mac Roman doesn't have become `?`.
- **Forms.** It supports text and password fields, check boxes, radio
  buttons, hidden fields and submit buttons, sent by GET or POST
  (`application/x-www-form-urlencoded`, UTF-8).
- **Moving around.**
  - Buttons: Back, Forward, Reload/Stop and Home.
  - An address bar. Words that aren't an address are searched with
    FrogFind.
  - Bookmarks: choose **Go > Bookmark This Page** to save a page, then
    **Go > Bookmarks** to open the saved list. Up to 32 web addresses are
    kept in `Web Bookmarks.nf` at the boot volume's root.
  - A scroll bar, plus the arrow keys, Page Up/Down, Home and End.
  - Tab moves to the address bar. Escape stops a page that is loading.
- **Local files.**
  - *File > Open File…* reads an HTML or text file.
  - The Finder opens `.html` and `.htm` files with the browser.
  - Links between files in the same folder work. The sample card has two
    such pages, in `Web Pages`.
- **Window.** It can be resized and zoomed. The page is laid out again for
  the new width, and form fields keep what was typed in them.

![A local page with styles, a list, a table and preformatted text](media/ninefold-browser-page.png)

## What it doesn't do (yet)

- **TLS 1.2 only.** Sites that require TLS 1.3 are not supported. The
  clock has no timezone setting: set it to UTC for certificate date
  checks. The bundled root certificates are a snapshot and need periodic
  updates as certificate authorities change.
  These links on the start page work over plain HTTP:
  - [FrogFind](http://frogfind.com/) turns search results and modern
    pages into simple HTML.
  - [68k.news](http://68k.news/) has headlines.
  - [info.cern.ch](http://info.cern.ch/) is the first web site.

  These are third-party sites, not part of Ninefold.
- **No JavaScript or embedded pictures yet.** CSS support is limited to embedded
  rules and inline styles; it does not load external stylesheets or handle
  box layout, backgrounds, positioning or responsive media rules. Tables
  are not laid out as grids.
- **No cookies, downloads or proxy settings.**
- **One page at a time**, up to 2 MB of HTML.

## How it is built

| File | What |
|------|------|
| `apps/browser/core.c`, `core.h` | URLs, HTTP heads and chunked bodies, character sets and references, HTML layout into positioned runs, hit testing. Has no Ninefold calls, so it is tested on the host. |
| `apps/browser/browser.c` | The application: window, toolbar, scroll bar, drawing with QuickDraw, HTTP fetch state machine, JPEG/BMP image view, history, forms, files and Apple events. |
| `apps/browser/tls.c`, `trust_anchors.inc` | BearSSL TLS 1.2 transport and generated trust-anchor snapshot. |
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

The image viewer uses the JPEG and BMP decoders already in Ninefold,
limited to 512 × 384 pixels to keep its temporary buffers within the
browser's 4 MB Toolbox heap.

Fetching runs a step at a time from the event loop:
`DNS → connect → send → receive`, with time limits. The window stays
responsive while a page loads, and Stop works. The page buffers are
static (about 6 MB), so the heap stays small.

## Tests

- `make test` runs `tests/host/test_browser.c` (3,103 checks, under
  AddressSanitizer and UBSan). It covers:
  - every example in RFC 3986 §5.4;
  - HTTP heads and chunked bodies, including damaged ones;
  - layout: wrapping, styles, whitespace and `<pre>`, lists, tables,
    anchors, forms and character sets;
  - 3,000 rounds of fuzzing with small buffers.
- **Checked in QEMU:**
  - the desktop icon starts the browser, and the start page draws;
  - links, Back and Forward work;
  - the address bar and the start page's search form build the right
    FrogFind address;
  - the sample card's local pages open from the Finder, and links
    between them work;
  - the scroll bar works.

  QEMU's Raspberry Pi machine has no network device Ninefold can drive,
  so there the browser shows its "Not connected" page.
- **On a real Pi 400** (0.49.1): pages load over Ethernet, reported by
  the project's owner.

