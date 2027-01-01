# Pocket Post

Photos, files and words between a Ninefold and a phone. Nothing is installed on
the phone: point its camera at the square in the window, tap the link, and a
page opens. Original code, pictures, words and sounds, in `apps/pocketpost`.

| From the phone | From this computer |
|---|---|
| **Photos**, one or many, and films | **Send File…**, or drop files on the window |
| **Files**, of any kind | type in the line at the foot and press Return |
| words typed or pasted into the page | **Clipboard** sends what was copied last |

What comes is kept in `Downloads/From My Phone`, under its own name ("Photo 2.jpg"
if there is one already), and never opened by itself. **Open**, **Show in Folder**,
**Copy** and **Open the Link** are under each thing. What goes turns up on the
phone's page at once; a picture is shown there, and holding a finger on it
keeps it in the phone's own photos. Pictures in HEIC, Apple's newer kind, are
turned into JPEG by the phone before they leave it, if it can.

A phone can have the page on its Home Screen, and it works for as long as the
code and the computer's address stay the same. The program has to be open:
**Phone > Open When the Computer Starts** sees to that, and then it stays hidden.
News from it slides up over whatever is in front.

## Who can get in

- The link has ten letters in it that nobody could guess (about 49 bits, from the
  chip's random numbers). Without them the computer says nothing about itself.
- It answers only addresses on its own network, and only while it is open.
- The phone sees what was sent to it, and nothing else on the disk. Nothing can be
  deleted or changed from there.
- **Phone > New Code…** locks out every phone that has the old one.
- **It is not secret from the house.** A page without a certificate can't be
  sealed, so somebody on the same Wi-Fi with the right tools could read what
  passes. (Between two Ninefolds, [Over the Fence](FENCE.md) is sealed.)

If the phone says that it can't connect: both must be on the same Wi-Fi, and not
on one for guests, which often keeps its visitors apart.

[Sharing](SHARING.md), in Settings, is the other way: whole folders, for any
computer with a browser, with a password to type.

## How it is made

`web.h` is the server: eight connections, looked at sixty times a second, with a
list that is held back until there is something new in it, so the page needs to
ask only once. `page.html` is the page, all in one piece. `pocketpost.c` is the
window; the square is `src/ui/qr.c` in version 3, 29 dots a side.

`tests/host/test_pocketpost.py` has a phone that behaves, several at once, and
some that don't: wrong codes, halves of files, damaged questions.
