# Flipside (2.0)

A program for Soulseek, the network where people let each other fetch the
music they have. It is for things you may share and fetch: your own music,
recordings whose makers allow it, music out of copyright. Original code in
`apps/flipside`, written from the published notes on the protocol (Nicotine+'s
`doc/SLSKPROTOCOL.md`); no code of other programs.

![Flipside, with the invented people of tests/pretend/soul.h](media/ninefold-flipside.png)

## Using it

- **Sign in** with any name nobody has taken; it is yours from then on. **Make
  One Up** makes a password for you.
- **Search** for a singer, a song or a record. A word with `-` before it leaves
  things out. Click a column's name to sort by it; double-click a file to fetch
  it. **Fetch the Folder** gets a whole record, **See What They Have** shows
  all that somebody shares.
- **Downloads** go to **Downloads/Soulseek** on the card, a folder for each
  record. One that is cut off goes on from where it was, the next day too.
- **Several searches** at once, as many as eight, each with its own list. **A
  Wish** is asked again every so often, for as long as Flipside is open, and
  tells you when something turns up.
- **People**: private messages, and friends: who is about, who is away, and what
  they share. **About Them** shows what they say of themselves.
- **Rooms**: the list of the network's rooms, and as many as eight open at once.
- **Sharing**: nothing, until you tick a box: the folder "Shared for Soulseek",
  and the Music folder if you like. Many people give only to those who share.

## How safe it is, and isn't

Soulseek itself has no encryption, and no program can add it: the name, the
password, searches, messages and files cross the internet as they are, and the
people you deal with see your network address. The sign-in window says so. **Use
a password that you use nowhere else.** The server has no way to send you a
lost one.

What Flipside sees to:

| | |
|---|---|
| Sharing | nothing unless chosen; files are looked up in the list of what is shared, by name, so that no path anybody sends can reach the rest of the card |
| What comes | only files you asked for, from the person you asked, of the size they said; only into Downloads/Soulseek, under names made plain |
| Files that aren't what they say | the first bytes are compared with the name: a program that calls itself a song is pointed out. Programs are left out of folders, and never run |
| Who can be called | nobody can make it call a machine in your home: private addresses are refused |
| Floods | limits on links, on what each may send, on memory (packed lists that would unpack to something huge are dropped), and places kept free for your own links |
| Pests | Don't Hear Them: no words from them, no files to them |
| The password | is kept on the card only if you say so, and then as it is: anyone with the card can read it |

## What it does and doesn't

People's pictures, private rooms and the distributed search network's upper
branches are not there: it takes searches from its parent, and has no children. If neither side can be called, nothing can be fetched; it helps to
have the router pass port 2234 on to the computer (Limits > Let Others Call In
turns the port off altogether). Encrypted ("obfuscated") peer links are not used:
they hide nothing from anybody who looks.

## How it is made, and tried

| File | |
|---|---|
| `wire.h` | The notation, with every length checked; names; what a file really is |
| `soul.h` | The engine: the server, people, searches, fetching, giving |
| `flipside.c` | The window |

`tests/host/test_soul.c` runs the engine on a PC under AddressSanitizer and
UBSan: fed rubbish (400,000 messages, three times over, in every full test), and
through `test_soul.py` (when `SLSK` names a Python with the `aioslsk` package),
among a small server, another make of Soulseek and a stranger who tries things:
56 checks, with files compared byte for byte both ways.

It has **not** been tried against the real server: the machine it was made on
can't reach it.
