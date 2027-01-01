# Ninefold Navigator

Ninefold has a small web browser, **Ninefold Navigator** (since 0.49; version 2.0
came with 0.83, 2.1 with 0.84 and 3.0 with 1.0; 3.1, in the Corner Shop, goes to addresses
other programs hand it). Its icon is on the
desktop, above the Bin. The program is `Applications/Ninefold Navigator` on the
card.

![Ninefold Navigator's start page, in QEMU](media/ninefold-browser-home.png)

**This is not a port.** Ninefold Navigator is new code written for Ninefold
(`apps/browser`). It is a native Ninefold application like Sketch, Notes
and Sonar ([NATIVE.md](NATIVE.md)). No browser engine, library or Apple
code is in it. It follows public specifications:

- RFC 3986 for URLs: parsing, resolving relative links and dot segments.
- RFC 9112 for HTTP/1.1 messages: status line, headers, chunked bodies.
- The WHATWG HTML Living Standard for the elements and character
  references it handles.
- The W3C's CSS specifications for the parts of style sheets it follows,
  and RFC 6265 for cookies.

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
  fit. *View > Show Pictures* turns them off.
- **A start page** (*Home*, `about:home`): a view that follows the time of
  day, a search field, eight places to begin, your newest bookmarks, the
  pages you read last, and a tip. All the tips are one click away. The
  places are other people's sites, mostly words, so they do well without
  scripts; the pictures for them are Ninefold's own, not the sites' logos.
- **HTML layout.** Its own engine lays out pages in Ninefold's smooth fonts.
  - Tables are real grids: column widths from their contents and from
    `width`, cells over several columns or rows, alignment, borders,
    backgrounds, and tables inside tables (eight deep).
  - Colours and alignment from the HTML and from style sheets. Text
    that would be too close to its background to read is made black or
    white.
  - Headings, paragraphs, lists, bold, italic, underline and typewriter
    text, `<font>`, `<pre>`, block quotes and rules.
  - Links, anchors (`#name`, `id`) and `<base>`. The address of the link
    under the pointer is in the status bar.
- **Style sheets** (since 2.1), from `<link>`, `<style>` and `style`
  attributes. *View > Use Style Sheets* turns them off.
  - Selectors by element, class, `id` and `*`, inside or directly inside
    others, with the usual order of importance and `!important`.
  - `@media` by the window's width, `@supports`, `@layer`, and variables
    (`var()`).
  - Colours, backgrounds, font size, weight, slant and family, underlines,
    capitals, alignment, margins, padding, borders, widths (a column in the
    middle of the window), bullets, what is hidden, and menus whose items go
    side by side.
  - Since 3.0, **pages in columns**: floats with the text flowing round them,
    `flex` rows and columns (wrapping, growing, shrinking, spacing) and `grid`
    with its tracks and named areas. Also line height, `calc()`, `min()`,
    `max()` and `clamp()`, `vw` and `vh`, left borders, labels with a
    background, and selectors by attribute, by position (`:first-child`,
    `:nth-child()`), `:not()`, `:is()`, `:where()` and `+`.
  - Rules it can't follow are left out; the rest of the sheet still counts.
    The page shows at once and is laid out again when its sheets are here.
- **Tabs** (since 2.1). Command-T opens one, Command-W closes it, and
  Control-Tab goes to the next; there can be eight. Command-click a link, or
  use *Open Link in New Tab*, and it loads behind the page you are reading.
  Each tab has its own Back and Forward, and keeps what was typed into its
  forms.
- **History** (since 2.1). *Go > History* (Command-Y) lists the last 400 pages
  by day. Links to pages you have read have a colour of their own, unless the
  page sets one. The address bar fills in places you have been as you type:
  first the site, then, once you type past the slash, the page.
- **Cookies** (since 2.1), so sites can keep you signed in. A cookie goes back
  only to the site it came from, and secure ones only over a secure
  connection. Pictures and style sheets from other sites neither get nor
  leave any, so they can't follow you around. The History page has links to
  forget them all, and the pages too. Both are plain files in
  `ninefold/Preferences`.
- **Preferences** (since 3.0; *Edit > Preferences*, Command-;): the home page,
  what new tabs show, the search engine (FrogFind, DuckDuckGo, Wikipedia or
  Wiby), text size, pictures, style sheets, whether cookies are kept, forgotten
  at Quit or refused, and whether the pages you read are remembered.
- **Google** (since 3.0). Its front page opens. Its *results* are drawn by
  JavaScript, for every browser, so a search made there is looked up with the
  search engine in Preferences, and the status bar says so. A box in
  Preferences turns that off.
- **It says who it is.** Its `User-Agent` is
  `Mozilla/5.0 (Ninefold; ARM64) NinefoldWebBrowser/3.0`. Before 3.0 it began
  `Mozilla/4.0`, and some sites answered with "update your browser".
- **Pages that send you on** with `<meta http-equiv="refresh">` within five
  seconds are followed (since 3.0).
- **Text size** (since 2.1): *View > Larger Text* and *Smaller Text*
  (Command-+ and Command-−), for all pages, and remembered.
- **View Source** (Command-U) shows the page's HTML in a tab.
- **Your own home page:** *Go > Use This Page as Home*.
- **Bookmarks.** Command-D keeps the page in the Bookmarks menu.
  *Show All Bookmarks* lists them, with a link to remove each. They are in
  `ninefold/Preferences/Ninefold Navigator`.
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
  - Picture buttons: Back, Forward, Reload/Stop, Home, Bookmark (the star
    is gold on a page you keep; click again to let it go) and History.
  - The address bar and the tabs show what a page is: from the web, secure,
    a file, or one of the browser's own.
  - While a page is on its way the pointer is an hourglass
    ([DESKTOP.md](DESKTOP.md#the-busy-pointer)). You can still click.
  - An address bar. Words that aren't an address are searched with
    the search engine chosen in Preferences.
  - A scroll bar, plus the arrow keys, Page Up/Down, Home and End.
  - Tab moves to the address bar, or to a form's next field. Escape stops
    what is loading.
- **Local files.**
  - *File > Open File…* reads an HTML or text file.
  - The Finder opens `.html` and `.htm` files with the browser.
  - Links between files in the same folder work. The sample card has two
    such pages, in `Documents/Web Pages`.
- **Window.** It can be resized and zoomed. The page is laid out again for
  the new width, and form fields keep what was typed in them.

![Two tabs, and a page with a style sheet of its own](media/ninefold-browser-tabs.png)

![A local page with styles, a list, a table and preformatted text](media/ninefold-browser-page.png)

## What it doesn't do (yet)

- **No JavaScript.** Many modern sites open but show little without it.
  These links on the start page suit the browser best:
  - [FrogFind](http://frogfind.com/) turns search results and modern
    pages into simple HTML.
  - [68k.news](http://68k.news/) has headlines.
  - [info.cern.ch](http://info.cern.ch/) is the first web site.

  These are third-party sites, not part of Ninefold.
- **HTTPS only with TLS 1.3.** Sites that have only TLS 1.2 are refused
  with a message.
- **Style sheets only in part.** Nothing is placed freely on the
  page (`position`), and columns, tables and floats go 14 deep. `@import`,
  background pictures and animations are left out.
- **No signing in where a page needs JavaScript** for it, as many do.
- **No WebP, SVG or proxy settings.**
- Pages of up to 2 MB of HTML, 300 pictures of up to 6 MB and 24 style sheets
  of up to 1 MB each.

## How it is built

| File | What |
|------|------|
| `apps/browser/core.c`, `core.h` | URLs, HTTP heads and chunked bodies, character sets and references, HTML layout into positioned runs, hit testing. Has no Ninefold calls, so it is tested on the host. |
| `apps/browser/style.c` | Style sheets: reading them, and which rules count for an element. Part of the core. |
| `apps/browser/cookies.c` | The cookies: which to take, and which to send where. Also tested on the host. |
| `apps/browser/fetch.h` | Fetching one thing from a server, a step at a time: page, pictures and saved files each have their own. Tested on the host against real servers. |
| `apps/browser/browser.c` | The application: window, toolbar, scroll bar, drawing with QuickDraw, pictures, bookmarks, finding, selecting, saving, tabs, history, forms, files and Apple events. |
| `apps/browser/resources.py` | Menus, window, About box, `SIZE`, icons, the start page (`'TEXT'` 128, with places like `%HELLO%` that `browser.c` fills in) and the tips. |
| `art/browser`, `tools/browserart.py` | The toolbar's and the start page's pictures (original), and the program that draws them. |
| `tools/icons.py` `web_browser_app` | The icon: a globe and a page. It is drawn as the app's own icon and as ROM family 9010 for the desktop. |

The layout keeps the page's runs: words, rules, bullets and form boxes,
each with a position, a style and an optional link. Drawing, scrolling
and clicking only read those runs. Ninefold's fonts are used as four
families:

- the Ninefold Book serif for body text;
- Sans for buttons, fields and the window around the page;
- Mono for typewriter text;
- Grotesque for headings and for pages that ask for a sans-serif.

Sizes run from 9 to 24 points (Mono stops at 14).

Fetching runs a step at a time from the event loop:
`DNS → connect → send → head → body`, with time limits. The window stays
responsive while things load, and Stop works. The page is painted off the
screen and copied to the window, so it doesn't flicker. Pictures are
decoded by the toolbox (`NFOpenPictureData`, `NFShowPictureOver`, which lets
the page show through a picture's clear parts) and kept
from page to page until their memory is needed.

## Tests

- `make test` runs `tests/host/test_browser.c` (5,420 checks, under
  AddressSanitizer and UBSan). It covers:
  - every example in RFC 3986 §5.4;
  - HTTP heads and chunked bodies, including damaged ones;
  - layout: wrapping, styles, whitespace and `<pre>`, lists, tables,
    anchors, forms and character sets;
  - tables, colours, pictures' places, menus, finding and copying;
  - floats, flex rows, grids, selectors and lengths worked out;
  - style sheets: which rule wins, variables, `@media`, damaged ones, boxes,
    menus, and one made to take as long as it can;
  - cookies: hosts, paths, dates, secure ones, other sites, and 20,000 made-up
    ones;
  - 3,000 rounds of fuzzing with small buffers.
- `tests/host/test_fetch.py` runs the fetcher against 30 local servers, good
  and bad: cut off, slow, going round in circles, not secure, not web servers, or
  setting cookies.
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
    selecting and copying, a form, a download, pages that are missing or
    have moved, a page with a style sheet, tabs in front and behind, cookies
    from a sign-in, the History page, filling in addresses, text sizes, View
    Source, the Control-click menus, the star, the start page, and settings kept from one run to the
    next.

  **Not checked yet:** versions 2.0 to 3.0 on a real network, and the start
  page's eight places among them.

  For 3.0, saved copies of seven real pages (Google's front page, Wikipedia,
  GOV.UK, PyPI, Hugging Face, Hacker News) were laid out by the same core on
  the host and looked at. The copies are not in the repository.

  QEMU's Raspberry Pi machine has no network device Ninefold can drive,
  so there the browser shows its "Not connected" page.
- **On a real Pi 400** (0.49.1): pages load over Ethernet, reported by
  the project's owner.
