# Earshot

Podcasts for Ninefold (`apps/earshot`, original code). Find a show,
follow it, and carry on where you left off.

## Using it

* **Home** has what is half heard ("Carry on listening") and the new
  episodes of the shows you follow. Before there are any, it has a shelf
  of shows to start with, and topics.
* **Find Shows** asks two free, open directories at once: gpodder.net and
  fyyd.de. Type a name, a maker or a subject; or paste the address of a
  show's feed, for one that no directory knows.
* **A show's page** has its picture, what it's about, and every episode it
  offers. Click an episode for its notes, and Play, Up Next, Download and
  Played. The search field there looks through the episodes.
* **The player** goes back 15 seconds and forward 30, plays at 0.8 to 2
  times the speed (voices keep their pitch), and stops by itself after a
  while, or when the episode ends (Sleep). Space plays and pauses; the
  left and right arrows jump; up and down go through the episodes.
* **Downloads** go to `Podcasts` on the disk, as ordinary MP3 files, so the
  Jukebox can play them too. "Download New Ones" on a show's page does it
  for each new episode by itself.
* **File > Read a List of Shows** takes an OPML file, which is what other
  podcast programs save; Save a List makes one.

It goes on playing behind other programs, and looks for new episodes every
half an hour while it's open.

## What it can't do

It plays MP3, which is what nearly all shows use; an episode in another
form (AAC) says so. Shows sold behind a password aren't handled. Nothing is
sent anywhere but the words of a search, to the two directories, and the
requests for the shows themselves.

## How it's made

| File | What |
| --- | --- |
| `pod.h` | reads the directories' answers; stretches the sound (overlapping pieces, matched where they join) |
| `play.h` | plays a file or a stream: a 6 MB store, going back for more where the line drops, MP3 with or without a table of places |
| `earshot.c` | shows, episodes, places, pictures, downloads, and what is written down |
| `face.h` | the window |

Feeds are read with Paper Round's reader (`apps/paperround/feed.h`). What it
remembers is in `ninefold/Earshot` on the disk: the shows followed, the
episodes kept, and the place reached in each. `tests/host/test_earshot.c`
tries the directories' answers (20,000 of them damaged) and the stretching
at every speed.
