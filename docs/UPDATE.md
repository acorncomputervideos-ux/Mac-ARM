# Software Update

Since 0.997 a new version of Ninefold goes onto the card from a file, and
the card need not be written again. Documents, settings and everything you
added stay as they are.

## Using it

Since 1.2 the easiest way is [Corner Shop](SHOP.md), which fetches the new
version and opens it here. By hand:

1. Put `Ninefold-X-Update.zip`, as it is, on a USB disk and plug it in; or
   send it to the computer from another one or a phone with
   [Sharing](SHARING.md); or copy it onto the card.
2. Choose **Software Update** in the Indigo menu. It looks in the top level,
   Documents, Downloads, Desktop Folder, Applications and Music of every disk
   and shows the newest update, with what is new in it.
3. Click **Install**. The update is checked and unpacked beside what is in
   use, and you can carry on working.
4. Click **Restart**. The files change places as the computer restarts.
   (Any later Restart or Shut Down installs it as well.)

**Go Back to X** returns to the version before, which stays on the card until
the next update. The newer one is then kept in the same way.

From a version before 0.997: write the card once more, or copy `kernel8.img`
out of the update onto the card with another computer, start, and install the
same update for the rest.

If a new version should not start at all: put the card in another computer and
copy `ninefold/Previous System/kernel8.img` over the one at the top level.

If a new version won't start, [Rescue](RESCUE.md) goes back to the one before.

## How it works

`tools/mkupdate.py` (`make update`) packs the kernel, the System file, the
dictionary, the desktop pictures and the programs with a list,
`Ninefold Update.txt`, of each file's SHA-256 and size. The code is
`src/kernel/update.c`; the panel, `src/ui/updatepanel.c`.

- **Prepare.** Every file in the .zip is unpacked in memory and compared with
  the list before anything is written. Those that differ from what is on the
  card go into `ninefold/Update`, and are read back and checked again. A
  program's place in its window and its label are carried over.
- **Install.** `fat_exchange` makes two files change places by writing one
  sector of each one's folder; nothing is copied. The kernel is last. If
  something can't be done, all that was done is undone.
- **Cut off?** `ninefold/Update in progress.txt` is there from the first
  exchange to the last. The next start-up finds it and finishes the work:
  every step looks at what the files hold first, so it can be repeated.
- **What it may touch** is fixed in the kernel, whatever an update's list
  says: the kernel, the System file and dictionary, and the folders
  Applications, Indigo Menu Items and Desktop Pictures. Never documents,
  settings, the Raspberry Pi's firmware or `config.txt`.

`tests/host/test_update.c` installs an update with the power cut after every
single write, again during the repair, and while going back; with every write
refused in turn; on a full disk; and with 120 damaged updates.

## One application only

That is the Installer's work, and needs no restart: [INSTALLER.md](INSTALLER.md).

## What it doesn't do yet

The panel itself does not fetch updates from the Internet ([Corner
Shop](SHOP.md) does, and opens them here), and **an update is not signed**:
the check shows that a file is whole, not who made it. Install only updates
from someone you trust.
