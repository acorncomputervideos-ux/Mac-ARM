# Ninefold Navigator

Ninefold has a small web browser, **Ninefold Navigator** (since 0.49; version 2.0
came with 0.83, 2.1 with 0.84, 3.0 with 1.0 and 4.0 with 2.1; until 4.0 it was called
Web Browser). Its icon is on the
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
- ECMA-262 for JavaScript, and the DOM and HTML standards for what scripts
  can reach.
- The WebP container, VP8 and lossless formats, and SVG 1.1.

The character-set tables (Windows-1252 and the Unicode to Mac Roman map)
were generated from Python's codecs.

## What it does

- **Pages over HTTP and HTTPS** ([TLS.md](TLS.md); TLS 1.3, and since 4.0
  TLS 1.2 for older sites).
  - It speaks HTTP/1.1, reads chunked and plain bodies, and follows up to
    eight redirections.
  - A padlock stands in the address bar for a page that came securely.
    A secure page's pictures are fetched securely too.
  - Text that isn't HTML is shown as it is. A picture's address shows the
    picture. For anything else it offers to save the file.
- **Pictures:** JPEG, PNG, GIF and WebP (moving ones move), SVG and BMP, up to three
  fetched at a time while you read. The page keeps their places, and what
  you were reading stays put as they arrive. A picture too wide is made to
  fit. *View > Show Pictures* turns them off.
- **A start page** (*Home*, `about:home`): a view that follows the time of
  day, a search field, eight places to begin, your newest bookmarks, the
  pages you read last, and a tip. All the tips are one click away. The
  places are other people's sites, mostly words, so they come
  quickly and look right; the pictures for them are Ninefold's own, not the sites' logos.
- **JavaScript** (since 4.0). Its own engine (`apps/browser/js*`), written from
  the ECMAScript specification, runs the scripts in pages.
  - Scripts can change the page, answer clicks, typing and timers, fetch more
    with `fetch` and `XMLHttpRequest`, and keep things in `localStorage`.
  - They run a slice at a time on a stack and in memory of their own, so a
    script that goes wrong or never ends can't take the computer with it: Stop
    stops it.
  - *Edit > Preferences* turns it off.
- **The Reader** (since 4.0). When a page is an article a *Reader* button stands
  at the end of the address bar. It (or Command-E) shows the words and
  pictures of the article alone, in big type, on paper, white or night. It
  works the page out on your computer; nothing is sent anywhere.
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
  - Since 4.0: `position`, rounded corners, shadows, gradients, background
    pictures, `object-fit`, `aspect-ratio` and `@import`.
  - Rules it can't follow are left out; the rest of the sheet still counts.
    The page shows at once and is laid out again when its sheets are here.
- **Tabs** (since 2.1). Command-T opens one, Command-W closes it, and
  Control-Tab goes to the next; there can be eight. Command-click a link, or
  use *Open Link in New Tab*, and it loads behind the page you are reading.
  Each tab has its own Back and Forward, and keeps what was typed into its
  forms.
- **Private tabs** (since 4.0; Command-N). Their pages aren't put in the History,
  and their cookies and `localStorage` are kept apart from the others' and
  forgotten when the last private tab closes. The sites, and whoever runs the
  network, still see the visits.
- **Reopen Closed Tab**, in the File menu, for the last ten (since 4.0).
- **Pick Up Where You Left Off** (since 4.0), in the Go menu and on the start
  page, opens the tabs of last time where you had scrolled to. Preferences can
  make it do so by itself.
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
  what it begins with, what new tabs show, the search engine (FrogFind, DuckDuckGo, Wikipedia or
  Wiby), text size, pictures, style sheets, whether cookies are kept, forgotten
  at Quit or refused, and whether the pages you read are remembered.
- **Google** (since 3.0). Its front page opens. Its results don't always open
  in small browsers, so a search made there is looked up with the search
  engine in Preferences, and the status bar says so. A box in Preferences
  turns that off.
- **It says who it is.** Its `User-Agent` is
  `Mozilla/5.0 (Ninefold; ARM64) NinefoldNavigator/4.0`. Before 3.0 it began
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
- **Find** (Command-F, Command-G). The words are typed in the status bar,
  and every place they are lights up as you type (since 4.0), with a count.
  Return goes to the next and Shift-Return to the one before. Capitals don't
  matter, and it finds across line ends.
- **Copy.** Drag over text to select it, or double-click a word.
  Cut, Copy and Paste work in the address bar and in forms.
- **Downloads** (since 4.0; *Go > Downloads*, Command-J). Files go into the
  Downloads folder, one after another, while you read on. The list shows how
  far they are, opens them or their folder, and tries again with those that
  failed. *Download* in the Control-click menu asks where to put the file. *Save Page As* keeps a page's HTML.
- **Control-click** (or the right button) on a link or a picture opens it,
  copies its address or downloads it.
- **Text encoding.** It reads UTF-8, ISO 8859-1 / Windows-1252 and Mac
  Roman, from the HTTP header, `<meta charset>`, or by looking at the
  bytes. It shows them in Mac Roman, the character set of Ninefold's
  fonts. Characters Mac Roman doesn't have become `?`.
- **Forms.** It supports text and password fields, pop-up menus, check
  boxes, radio buttons, hidden fields and submit buttons, sent by GET or POST
  (`application/x-www-form-urlencoded`, UTF-8). Since 4.0 a text area is a
  box of several lines, and the arrow keys and the mouse move the insertion
  point in every field.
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

![The Reader, and Find lighting up every place a word is](media/ninefold-browser-reader.png)

![Two tabs, and a page with a style sheet of its own](media/ninefold-browser-tabs.png)

![A local page with styles, a list, a table and preformatted text](media/ninefold-browser-page.png)

## What it doesn't do (yet)

- **Not all of JavaScript.** There are no modules (`import`), no shadow DOM, no
  `canvas` and no workers, so sites that draw themselves, like maps, don't
  work, and the biggest sites can be slow or come out odd.
  [FrogFind](http://frogfind.com/) turns many of those into simple HTML; it is
  a third party's site, not part of Ninefold.
- **No video or sound** in pages.
- **Style sheets only in part.** There is no `::before`, no animation, no
  letter spacing, and boxes that scroll inside are shown whole. Columns, tables
  and floats go 14 deep.
- **SVG** without text, masks, filters and patterns.
- **Secure sites** that have only ciphers older than AES-GCM and ChaCha20 are
  refused with a message.
- **No proxy settings.**
- Pages of up to 2 MB of HTML, 300 pictures of up to 6 MB and 24 style sheets
  of up to 1 MB each.

## How it is built

| File | What |
|------|------|
| `apps/browser/core.c`, `core.h` | URLs, HTTP heads and chunked bodies, character sets and references, HTML layout into positioned runs, hit testing. Has no Ninefold calls, so it is tested on the host. |
| `apps/browser/style.c` | Style sheets: reading them, and which rules count for an element. Part of the core. |
| `apps/browser/js*`, `dom.c`, `alive.h` | The JavaScript engine, the document that scripts see, and what ties both to the page on show. Tested on the host. |
| `apps/browser/reader.h` | The Reader: which part of a page is the article, and that part as a page of its own. Tested on the host. |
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

- `make test` runs `tests/host/test_browser.c` (about 16,800 checks, under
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
  - the Reader: an article found, menus and adverts left out, a front page
    refused;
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
    next;
  - for 4.0: the Reader, private tabs, reopening, picking up, downloads, Find
    and text areas.

  **Not checked yet:** 4.0 on a real network, the start page's eight places
  among them, and TLS 1.2 against real old sites (only against OpenSSL here).

  For 3.0, saved copies of seven real pages (Google's front page, Wikipedia,
  GOV.UK, PyPI, Hugging Face, Hacker News) were laid out by the same core on
  the host and looked at. The copies are not in the repository.

  QEMU's Raspberry Pi machine has no network device Ninefold can drive,
  so there the browser shows its "Not connected" page.
- **On a real Pi 400** (0.49.1): pages load over Ethernet, reported by
  the project's owner.
