# Installer: one application at a time

A new application, or a newer version of one, doesn't need a new Ninefold. It
comes as a **package**, a file whose name ends in `.nfapp`.

![A package, opened](media/ninefold-installer.png)

## Using it

1. Get the `.nfapp` file onto the Pi: download it in Ninefold Navigator, send it
   with [Sharing](SHARING.md), or bring it on a USB disk.
2. Double-click it. The Installer shows what it is, its version and what is new.
3. Click **Install** (or **Replace**). It is ready at once, in Applications.

Quit the application first if an older version of it is open. The package can
go in the Bin afterwards.

Opened by itself, **Installer** (in Applications) lists what came from
packages, to open or to **Remove**. Removing takes the application away, even
if an older one came with Ninefold; documents, saved games and preferences stay.

A package may need a newer Ninefold than yours, if it uses something that was
added to the system since. It says so, and changes nothing.

## Making one

An application built from this repository:

    make package APP=Tessel VER=2.1 NOTES=notes.txt

makes `build/Death Keeps Time 2.1.nfapp`. Each line of the notes is a line
under "What's new". Any other files, for instance an application made in
[Tinker](TINKER.md) with its `._` file beside it:

    tools/mkpackage.py "Bill Splitter 1.0.nfapp" --name "Bill Splitter" --version 1.0 \
        --by "Your Name" --add "Bill Splitter=Applications/Bill Splitter" \
        --add "._Bill Splitter=Applications/._Bill Splitter"

A package is a `.zip` with each file at the place it has on the card, and
`Ninefold Application.txt`:

    Ninefold Application 1
    name Death Keeps Time
    version 2.0
    by Indigo Computers
    needs 1.0
    * What is new, a line for each
    file SHA-256 size Applications/Death Keeps Time

The first file is the application itself.

## How it works

The work is done by `src/kernel/package.inc`, which shares the machinery of
[Software Update](UPDATE.md).

- Every file is unpacked in memory and compared with its SHA-256 before
  anything is written. Then all of them are written to `ninefold/Installing`,
  and read back.
- `ninefold/Installing/list.txt` comes last. From then on the installation
  will be completed: the new files change places with the old ones, one sector
  each. If the power fails, the next start-up finishes it; before the list is
  there, the next start-up throws the unfinished work away.
- If the card refuses, everything that was done is undone.
- What the package brought is written down in `ninefold/Installed`, so that it
  can be removed, and so that files only the older version had go away.
- Whatever a package's list says, it can only bring files into Applications,
  the Indigo menu's items and the desktop pictures: never the kernel, the
  System file, documents or settings.

`tests/host/test_package.c` installs a newer version over an older one with
the power cut after every single write, and again during the repair; with
every write refused in turn; from 150 damaged packages; and removes it.

## What it doesn't do yet

The Installer itself does not fetch packages from the Internet
([Corner Shop](SHOP.md) does that, and hands them over), and **a package is not signed**:
the check shows that a file is whole, not who made it. An application can do
anything on the Pi that Ninefold itself can. Install only those from someone
you trust.
