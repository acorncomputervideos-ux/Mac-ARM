# Rescue (2.0)

When start-up goes wrong, a screen that offers ways back instead of the same
trouble again. Original code: `src/ui/rescue.inc` (part of `welcome.c`, for its
painter).

It comes by itself after two starts in a row that didn't finish; when a Shift
key is pressed while the computer starts; after "Restart in Rescue" in Find
Anything; or when there is a file called `Rescue.txt` in the card's `ninefold`
folder (put there with another computer, say).

- **Start as usual.** When it came by itself this is done after a minute, unless
  a key or the mouse is touched.
- **Go back a version**, to the one Software Update keeps ([UPDATE.md](UPDATE.md)).
- **Put things back from Safety Net**: everything in the backup chosen
  ([SAFETYNET.md](SAFETYNET.md)). The stick can be plugged in while the screen is up.
- **Start with plain settings**: only the name, the password, the keyboard, the
  clock and the network's settings stay. The old file is kept as
  `settings (set aside).txt`.
- **Mend Ninefold**: puts an update file found on the card or a USB stick on
  again. Only what differs is replaced.

## How it works

Each start writes `ninefold/Starting.txt` once the card has been read, with how
many there have been, and takes it away when the desktop or the login screen has
been up for twenty seconds, or at Restart or Shut Down. Another version starts
counting afresh.

The screen comes before the System file, the theme, the desktop picture or
anything else of the user's is opened, and draws with fonts from the kernel's own
resources.

It can't help if the kernel itself doesn't get as far as reading the card: see
the end of "Using it" in [UPDATE.md](UPDATE.md). It asks for no password; what it
offers doesn't show anybody's files, but the password goes back with the settings
if an old backup is put back.
