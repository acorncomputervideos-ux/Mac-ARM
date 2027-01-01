# Magpie (1.1)

A BitTorrent program: files that many people share, fetched a piece from each,
and passed on. It is for things you may share: free software, your own work,
recordings and films whose makers allow it. Original code in `apps/magpie`,
written from the published descriptions (the BEPs, bittorrent.org); no code of
other programs.

![Magpie at work, with the pretend people of tests/pretend/swarm.h](media/ninefold-magpie.png)

## Using it

- **Open** a `.torrent` file (or double-click one in the Finder), or **Add
  Link** for a magnet link. Clicking a magnet link in Ninefold Navigator copies
  it; Add Link then has it ready.
- What it fetches goes in the card's **Downloads** folder. Its room is taken at
  once, so that it can't run out halfway. If something else there has the name
  already, that is left alone and a number is added to the new one.
- **Files**: untick what you don't want. **People** and **Trackers** show who is
  linked and what the trackers say. **Speed** draws the last ten minutes.
- Double-click a torrent, or one of its files, to open what has been fetched.
- **Limits**: how fast to fetch and give, and when to stop giving: at twice the
  size, unless you choose otherwise.
- **Pause** keeps everything; **Remove** takes it off the list and leaves the
  files. If Magpie quits, or the power goes, it carries on next time from what
  is on the card. **Check Its Files** looks at every piece again.

It goes on working behind other programs, but only while it is open. Everybody
linked to a torrent can see the network address of the others: that is how
BitTorrent works.

## What it does and doesn't

| | |
|---|---|
| Torrents of version 1, and hybrid ones by that half (BEP 3, 47) | yes; version 2 only: refused, saying so |
| Magnet links, info from the people (BEP 9, 10) | yes |
| Trackers by HTTP, HTTPS and UDP (BEP 15, 23) | yes; all of a torrent's trackers are asked, not one tier at a time |
| Finding people without a tracker, the DHT (BEP 5, 43) | yes; it asks and adds itself, but keeps no lists for others |
| People telling of people (BEP 11) | yes; like the DHT, never for a private torrent (BEP 27) |
| Sharing: three who give most and one by luck; rarest pieces first | yes |
| Encrypted links, uTP, IPv6, web seeds | no |
| Opening a port on the router (UPnP) | no: others reach you only if port 6881 is passed on to the computer; fetching works without |

Eight torrents and 28 links at a time; 4,000 files and 204,800 pieces in a
torrent; pieces of up to 16 MB; files of up to 4 GB (the card's own limit).

## How it is made

| File | |
|---|---|
| `bencode.h`, `meta.h` | The notation; `.torrent` files and links. Names are made plain, so that nothing can leave its folder |
| `torrent.h` | The engine: people, pieces, whom to serve, saving |
| `announce.h`, `dht.h` | Trackers; the distributed hash table |
| `magpie.c` | The window |

`tt_step` does a little of everything sixty times a second and never waits. A
piece is put together in memory (24 MB at most for all), and then given to the
system's store ([NATIVE.md](NATIVE.md#large-files-piece-by-piece-0995)), which
checks its SHA-1 and writes it on another thread. Someone whose pieces turn out
wrong, or who sends what nobody asked for, is not spoken to again.

## Tests

`tests/host/test_torrent.py` runs the engine over real sockets, with
AddressSanitizer: with HTTP and UDP trackers, a hash table of forty nodes, two
of itself fetching from a third and from each other, a power cut, a spoilt
piece, a full card, ten sorts of peer that lie, hang or flood, and 6,000 rounds
of damaged torrents, messages, answers and links. If libtorrent is there (name
its Python in `LIBTORRENT`), the two programs fetch from each other as well.

`tests/pretend/swarm.h` puts seven people inside the program, to try the window
and the card in QEMU (`-DMAGPIE_PRETEND`; never on the card given out). There it fetched 300 MB, and
every piece on the card was right.

**Not yet tried** on a real Pi, or on the internet: this was made where neither
is at hand. HTTPS trackers have not been tried at all; the secure connection
itself is the one other programs use ([TLS.md](TLS.md)).
