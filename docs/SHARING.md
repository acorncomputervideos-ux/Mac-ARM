# File sharing (0.86)

For a phone, [Pocket Post](POCKETPOST.md) is easier.

Choose **Sharing…** from the menu at the left of the menu bar and turn it
on. The window shows an address such as `http://192.168.1.42/` and a
password such as `fern-4826-lark`. On any computer, phone or tablet in the
house, open that address in the web browser (or point the phone's camera at
the QR code) and type the password. Then you can:

- look through the disks and folders, and tap a file to see it or save it;
- send files here: **Send Files Here…**, or drop them on the page;
- make a new folder;
- fetch the start-up log (`ninefold/log.txt`), which helps to find out why
  something doesn't work.

What arrives shows at once in the Finder if its folder is open.

## What keeps it safe

- It is **off** until you turn it on. It stays on across restarts.
- Only computers on the **same local network** get an answer.
- Everything needs the password. After a wrong one there is a second's
  wait, and after ten, a minute's. **New Password** makes another and signs
  everyone out.
- The `ninefold` folder (settings, the Wi-Fi password, keys, mail) is not
  shared, apart from the log; nor are hidden items and the Bin.
- A file sent here never replaces one: a second `Photo.jpg` becomes
  `Photo 2.jpg`. Nothing can be deleted or renamed from afar.
- It is plain HTTP, not HTTPS: somebody already on your network and
  listening in could see the password and the files. Use it at home, not on
  a café's Wi-Fi.

Limits: files under 4 GB (FAT's own limit); a Mac file's resource fork is
not sent, only its data; folders are fetched a file at a time.

## How it is made

`src/net/share.c` is a web server written for Ninefold (original code), in
one kernel thread that polls up to eight connections. The window is in
`src/ui/ctlpanels.c`, the QR code in `src/ui/qr.c`.

Tests: `tests/host/test_share.py` signs in, fetches, sends, asks for parts of
files, tries to get at what isn't shared, sends rubbish and leaves half-way.
`make test` runs it with the server as a program of the computer that builds
Ninefold; `make test-net` runs it over Ninefold's own TCP/IP in QEMU. The
pages were also tried in Chromium at desktop and phone size, and the QR
codes read back with two readers. **Not yet tried on a real Pi 400.**
