# Corner Shop (1.2.1)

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

The shelf is a project of its own on GitHub, `ninefold-shop`, and a public
one: the shop has no password, so it can read nothing else. This project,
with Ninefold's source, can be private. The shop reads it over HTTPS from
`raw.githubusercontent.com`, branch `main`:

| | |
|---|---|
| `shelf.toml` | what is on the shelf, in words (edited by hand) |
| `files/` | the packages, pictures and icons |
| `catalogue.txt` | the list the shop reads (made by `tools/mkshop.py`) |
| `doom-source/` | the source of Ninefold Doom, which its licence asks for: with it, of Ninefold, the headers and packing tools that any program needs |

GitHub may go on serving the old list for about five minutes after a change.
The shop of Ninefold 1.2 looked in this project's folder `shop/` instead; that
stays until nobody uses it, and only offers the shop that looks in the new place.

## Putting something on the shelf

With `ninefold-shop` cloned beside this project:

    make publish APP=Tessel VER=2.2 NOTES=notes.txt     # an application
    make publish-system                                 # Ninefold itself

then commit and push `ninefold-shop`. That is all: every Ninefold with the shop is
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
- Packages are not signed. Whoever can write to `ninefold-shop` can put
  things on the shelf.

`apps/shop/shelf.h` reads the list and refuses anything odd in it (names
with a path, sizes too large, a list of another kind);
`tests/host/test_shelf.c` tests that with a real list and with damaged ones.

## What has been tried

In the emulator, with the shelf in a folder on the card in place of the
Internet (`-DSHOP_PRETEND`): getting, opening, updating, *Update All*, a
damaged file, no network, and the shop's own new version. On a PC, Ninefold's own TLS and HTTP code
(`apps/browser/fetch.h`, `src/net/tls.c`) fetched the list, the icons and
every package from GitHub itself, with GitHub's certificate checked. The
two together, on a real Raspberry Pi 400, have not been tried yet.
