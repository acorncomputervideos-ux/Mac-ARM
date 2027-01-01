# Over the Fence (2.0)

Two or more Ninefolds on the same network, as houses in a street. Original code
and design: `apps/fence` (`fence.c` the window, `street.h` the people, `link.h`
the line between two computers) and `apps/common/together.h` (one game on two
computers).

## Being neighbours

Open it on both. Each house that appears is a computer that has it open; its
colours and shape come from its key, so it looks the same on everybody's screen.
Click one and choose **Say Hello**. The same three words appear on both screens:
ask each other, aloud or on the telephone, and if they are the same both say
yes. That happens once. From then on the two find each other by themselves.

Nothing comes over the fence from somebody who isn't a neighbour but their name
and their knock, and nothing comes from a neighbour but talk until you say yes
to it.

* **Talk.** If they are out it waits, and goes when both are in.
* **Hand Something Over**, or drag files from the Finder onto the window. Both
  halves of a Macintosh file go. They are asked first; it goes into `Downloads/Over the
  Fence`, and is never opened by itself.
* **Play together**: New Balls Please, Square Go, Skirting Board Grand Prix and
  Chess, each on your own screen with your own keys or controller. Both need the
  game, in the same version.

In the Street menu: **Anybody Here Can See Me** (off: only neighbours
find you; if it is off on both, neither finds the other), **Open When the Computer Starts** (out of sight, until there
is news), and the sounds. Up to eight neighbours are kept.

## How private it is

Each computer makes a key for itself the first time. Two computers agree on a
new secret for every line (three X25519 agreements; HKDF with SHA-256) and seal
everything with ChaCha20-Poly1305. The one who calls promises its once-only key
before it sees the other's, so somebody in between has one try in about a quarter
of a million at the three words matching.

It is not for everything:

* this computer's key, the neighbours and the talk are kept in `ninefold/Preferences` on
  the card as they are, **not locked**: whoever has the card can read them;
* everybody on the network can see that two computers are talking, how much, and
  their names while **Anybody Here Can See Me** is on;
* it has not been looked over by anyone else. It uses the computer's own network
  only; it doesn't go over the internet.

UDP 5409 is for finding each other, TCP 5409 for the lines, UDP 5411 for games.

## A game in step

Both computers play the same game from the same seed, and all that is sent is
what each one's hands did, sixtieth by sixtieth. A step is taken only when both
sides' hands for it are known; what you do counts five steps later, on both, so
there is time for it to arrive. If packets are lost the game waits a moment and
goes on. Every 64 steps they compare a number made of the game's state, and stop
if it isn't the same.

For a game of your own, `together.h` begins with what to write. A game of
`game_step(in0, in1)` that uses no dice or clock but its own needs about a dozen
lines; `apps/common/sidebyside.h` is what the three small-screen games share.
Chess sends its moves the same way.

## Trying it without two computers

`tests/host/test_fence.c`, part of `make test`, is three computers on one: the
knock, damaged and false greetings, a line cut in the middle of a file, and 2,000
steps of a game with a fifth of the packets lost. For two whole Ninefolds:

    make BUILD=build-alt/net EXTRA="-DNET_SERIAL -I." build-alt/net/kernel8.img
    python3 tests/pretend/netserial.py SOCKET

and give each emulator `-serial unix:SOCKET` as its second serial port. That is
how it was tried; between two real Raspberry Pis, over Wi-Fi, it has not been yet.
