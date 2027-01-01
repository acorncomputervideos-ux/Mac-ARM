# Party Line (2.0): Internet Relay Chat

![A room](media/partyline.png)

A program of its own (in Corner Shop, under Internet; also on new cards). Original code, pictures and sounds, written from
RFC 1459, RFC 2812 and the IRCv3 specifications.

## Using it

The first time, choose a network (Libera.Chat, OFTC, hackint, Rizon, DALnet,
EFnet, Undernet, or any other server's address), a nickname, and press **Connect**. **Room List**
shows the network's rooms, the fullest first; double-click one to go in. Or
type `/join #room`.

- As many as **six networks** at once, and forty rooms and private talks.
- At the left, a number shows what is new; red when somebody called you.
- **Tab** finishes a name; the up arrow brings back what you typed;
  Page Up and the wheel go back through the talk (500 lines of each room).
- Click on a `#room` in the talk to go there; on a web address to open it in the
  Ninefold Navigator (with Option held, only to copy it); on a name to choose that
  person, and twice for a private talk.
- **For You** (Command-Y): the last hundred things said to you, wherever it was.
  Double-click one to go there.
- **Friends** (Command-R): who of them is about; a line and a sound when one
  comes. Add them with the Person menu or `/friend`.
- **What was said is remembered**: the last 150 lines of each room are there,
  paler, the next time, with a line for each new day. Talks with NickServ and
  the like are never kept. Preferences turns it off.
- **Quiet Here** (Room menu): a busy room no longer shows numbers or makes
  sounds, unless somebody calls you. It wears a moon.
- Who comes and goes: everybody, nobody, or only those who have been talking.
- Three looks: Paper, Evening and Green Screen.
- **Commands of your own**: `/alias hi /say Hello, $1!` and then `/hi Ada`. Also
  `/roll 2d6`, `/time`, `/cycle`, `/knock` and, for special occasions,
  `/haddock`.
- Bold, italics and colours: the Words menu.
- **Come Here Every Time** (Room menu) joins the room at each start.
- If the line goes, it calls again by itself and goes back to its rooms.
- Accounts: with a name and password it signs in before joining (SASL
  PLAIN), or by NickServ where there is no SASL. Never over a line that
  isn't secure.
- Preferences: words that call you, people you don't hear, times, who comes
  and goes, sounds, the size of the letters.
- `/help` lists the commands; `/raw` sends anything else as it is.

## What it doesn't do

- **No direct connections** between people (DCC), so no files.
- Secure lines need **TLS 1.3 or 1.2** and a certificate from a known authority.
  Some old networks have neither: untick Secure and use port 6667. Then
  anybody on the way can read the talk.
- Letters outside Mac Roman are shown as the nearest there is, or as `?`.
- Passwords are kept on the card as they are, unless "Keep on the card" is
  off (as in Letterbox, docs/LETTERBOX.md).
- The network sees your address on the internet, as with every IRC program;
  some hide it from the others once you have an account.

## How it is made

`apps/partyline/irc.h` is the talk with servers and has no windows in it;
`partyline.c` is the window. A line is sent every two seconds with ten
seconds' worth ahead (RFC 1459, 8.10), so that no server hangs up on us for
flooding; answers to other programs' questions (CTCP) are at least two
seconds apart.

Tests (`make test`): `tests/host/test_party.py` follows it through a
scripted server, plain and secure, in pieces of three bytes; a wrong
password, somebody else's certificate, a lost line; and, if it is
installed, a talk between two people on **ngIRCd**, a real server.
`test_party fuzz` feeds it 60,000 lines of rubbish. The window was looked at
in QEMU with a pretend network (`-DPARTYLINE_PRETEND`, never on the card).
**Not yet tried on a real network or a real Pi 400.**
