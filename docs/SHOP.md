# Corner Shop (1.2)

Corner Shop, in Applications, shows what there is for Ninefold on the
Internet: games, applications, and new versions of both and of Ninefold
itself. Each has a button: **Get**, **Update** or **Open**.

![Corner Shop](media/ninefold-shop.png)

- **Everything, Games, Internet, Applications** are the shelves. Click a
  row for its page: a picture, what it does, and what's new.
- **Updates** has a number beside it when something installed here has a
  newer version. *Update All* fetches them one after another.
- **Stop** gives up a download. Nothing is changed until a download is
  complete and checked.
- A new **Ninefold** goes to Downloads and opens in
  [Software Update](UPDATE.md), which asks before it restarts. In *Update
  All* it comes last.
- A program that is running can't be replaced: quit it first. A new Corner
  Shop goes to the [Installer](INSTALLER.md), and the shop quits.

Everything is free. There is no account, and the shop sends nothing about
the computer: it only asks for files. The shop looks when it is opened, or
with *Look Again*; it does not work in the background.

## Where the shelf is

The shelf is the folder `shop/` of the project's public repository on GitHub,
read over HTTPS from `raw.githubusercontent.com`:

| | |
|---|---|
| `shop/shelf.toml` | what is on the shelf, in words (edited by hand) |
| `shop/files/` | the packages, pictures and icons |
| `shop/catalogue.txt` | the list the shop reads (made by `tools/mkshop.py`) |

The shop asks the `main` branch and the working branch, and takes the list
with the higher issue number. GitHub may go on serving the old list for
about five minutes after a change.

## Putting something on the shelf

    make publish APP=Tessel VER=2.2 NOTES=notes.txt     # an application
    make publish-system                                 # Ninefold itself

then commit and push `shop/`. That is all: every Ninefold with the shop is
offered it. `NOTES` is a text file, one line for each thing that is new. A new
application first needs an entry in `shelf.toml`: shelf, icon (a drawing in
`tools/icons.py`), a line, a few sentences and, if there is one, a picture
(576 x 360).

## How it is kept safe

- The list and the files come over TLS, with the certificate checked.
- Each file's size and SHA-256 are in the list. A file that differs is
  thrown away: "It was damaged on the way."
- The package must be of the name and version the list promised, and is then
  installed by the [Installer](INSTALLER.md)'s own code, which checks every
  file in it and puts back what was there if something goes wrong.
- Packages are not signed. Whoever can write to the repository can put
  things on the shelf.

`apps/shop/shelf.h` reads the list and refuses anything odd in it (names
with a path, sizes too large, a list of another kind);
`tests/host/test_shelf.c` tests that with the real list and with damaged ones.

## What has been tried

In the emulator, with the shelf in a folder on the card in place of the
Internet (`-DSHOP_PRETEND`): getting, opening, updating, *Update All*, a
damaged file, and no network. On a PC, Ninefold's own TLS and HTTP code
(`apps/browser/fetch.h`, `src/net/tls.c`) fetched the list, the icons and
every package from GitHub itself, with GitHub's certificate checked. The
two together, on a real Raspberry Pi 400, have not been tried yet.
