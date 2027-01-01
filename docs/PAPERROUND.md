# Paper Round (1.0): the news, delivered

![The front page](media/paperround.png)

A reader of news feeds, for Ninefold 1.4: get it from the Corner Shop
(**Internet**). Many newspapers, blogs and websites publish a list of their
newest stories for programs like this to fetch; Paper Round fetches the lists
you choose and lays them out to read. No account, and nobody in the middle: it
asks each website itself, over a secure connection where the website has one.

Original code, pictures and icons, written from the published descriptions of
RSS and Atom.

## Using it

The first time, tick some of the papers it knows and press **Add**. For any
other, type a website's address (`example.com` will do): most say where their
feed is, and Paper Round finds it.

- **The Front Page** is made from what you haven't read: the newest of each
  paper, with a picture where there is one. Click a story to read it.
- At the left: **Everything**, **Unread**, **Saved**, then your papers in
  their folders. A number shows how many are unread.
- **Space** pages through the story, then goes to the next unread one: you can
  read the whole lot with one key. `J` and `K` go up and down the list, `S`
  saves a story, `/` finds, Return opens the story in Ninefold Navigator.
- **Saved** stories are kept until you let them go, even if the paper goes.
- **Read Aloud** reads the story to you.
- **Preferences**: how often to look, pictures, book type or plain, and words
  you would rather not hear about: stories with them are hidden.
- **Edwin** the cat walks across with the news when some has come, if you
  leave that on.
- **Save a List of Papers** writes the list as an OPML file, which other news
  programs read, and **Read a List of Papers** reads theirs.

Many papers put only the first lines in their feed: **Read it all where it
came from** opens the rest in Ninefold Navigator. (Ninefold Navigator 3.1 goes straight
there; an older one shows a link to click first.)

## How it works

- `apps/paperround/feed.h` has nothing of the Toolbox in it and is tested on a
  PC: a forgiving reader of XML; RSS 0.9x, 1.0 and 2.0 and Atom; their many
  ways to write a date; finding a feed in a web page; OPML; and the store each
  paper's stories are kept in.
- `apps/paperround/paperround.c` is the program. Stories are laid out by the
  Ninefold Navigator's engine (`apps/browser/core.c`) into the window's own picture.
  Nothing in a story is run, and pictures of a dot or two, there to count
  readers, are not fetched.
- Three papers are fetched at a time (`apps/browser/fetch.h`). A paper that
  says when it last changed is asked only for what is newer, and one that
  answers "too many requests" is left alone for hours.
- What it keeps is on the start-up disk: `ninefold/Paper Round` has a file for
  each paper, `ninefold/Preferences/Paper Round` the list and the settings.

## Tests

`tests/host/test_feed.c`, a part of `make test`: feeds of every kind, good and
broken, and thousands damaged at random, under the address and undefined
behaviour checkers. For looking at it without a network, `-DPAPER_PRETEND`
builds it with papers read from the card (`tests/pretend/papers.h`).
