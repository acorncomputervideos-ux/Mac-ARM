# Letterbox (1.2)

Electronic mail: a native program, `apps/letterbox`, original code,
pictures and sounds. It reads with IMAP and sends with SMTP.

## Setting it up

The first time, Letterbox asks for your name, address and password. It
knows the servers of Gmail, iCloud, Yahoo, AOL, Fastmail, Zoho and GMX, and
guesses `imap.` and `smtp.` in front of the address's own name for others;
either can be changed. A port other than 993 (IMAP) or 465 (SMTP) goes after
the name: `smtp.example.org:587`.

**Most big providers want an "app password"**, a separate password made for
one program in your account's security settings, not the one you sign in
with on the web. Letterbox says so, and where to make one, when it
recognises the address.

**Outlook, Hotmail, Live and MSN addresses won't work.** Microsoft only
lets mail programs in through its own sign-in web page, which Letterbox
cannot show. It says this rather than failing in a puzzling way.

## Using it

- Folders on the left, the letters of one above, the letter itself below.
  A blue dot is an unread letter; click the star to mark one you want to
  find again. New letters come in by themselves (a check every minute, and
  a sound like a letterbox), or with **Get Mail**.
- **Drag a letter to a folder** to put it there. Delete moves it to the
  Trash; deleting from the Trash is for good, and asks first.
- *Find in this list* narrows the list to letters with those words in the
  sender, the people it went to, or the subject.
- **Attachments** are along the bottom of a letter: click one to save it.
- A click on a **link** shows where it really goes, which is not always
  what its words say. *Open* takes you there in Ninefold Navigator;
  *Copy Address* copies it.
- **People you have written to** are remembered on the card ("Letterbox People" in
  the preferences): type two letters of a name or an address and Tab puts in the
  rest.
- **Save Letter as Text** (File menu) keeps a letter where you like.
- **Write**, **Reply**, **Reply to All**, **Forward**. Up to eight files,
  2.5 MB in all, can go with a letter. *Finish It Later* keeps one
  unfinished letter, also after a restart (but not its files).
- Letters made as web pages are shown as their words, with their links.
  Pictures in them are **not** fetched, so a sender cannot tell that you
  have read a letter.

## The password

The line to both servers is always TLS ([TLS.md](TLS.md)): on ports 993 and
465 from the first byte, on others after `STARTTLS`, and there is no way to
turn it off. The servers have to prove who they are before the password is
sent. A server that offers no TLS is refused.

*Keep the password on this card* writes it to `ninefold/Preferences` **as it
is, not locked**: whoever has the card can read it. Sharing
([SHARING.md](SHARING.md)) never shows that folder. With the box off it is
kept only until Letterbox quits. An app password is the better thing to
keep: it can be cancelled without changing your real one.

## What it does not do

- No POP3, no accounts that need a sign-in web page (OAuth), one account.
- Letters stay on the server; there is no copy on the card to read without a
  network.
- The newest 50 letters of a folder are listed, and 50 more with each *Fetch
  Older Letters*, up to 1000. *Find* looks only through those listed.
- Letters over 3.5 MB are fetched in part, and it says so.
- Characters outside Mac Roman (Greek, Chinese, emoji) show as `?`.
- Forwarding sends the words, not the attachments.
- No signed or encrypted letters (S/MIME, PGP).

## Inside, and how it is tested

`mime.h` takes letters apart and puts them together, `post.h` talks to the
servers, `sheet.h` is the paper to read and write on, `letterbox.c` the
window. A letter is written by a stranger, so all of `mime.h` is bounded.

- `tests/host/test_mail.py` checks 118 letters, both ways, against Python's
  mail library; `test_mail.c` adds 60,000 pieces of nonsense, under the
  address checker.
- `tests/host/test_post.py` runs pretend servers over real TLS: ordinary
  ones, a wrong password, an impostor's certificate, commands slipped in
  before `STARTTLS`, and rude or endless answers.
- `tests/pretend/mail.h` is a mail server inside the program
  (`-DLETTERBOX_PRETEND`, never on the card), to look at the window in an
  emulator that has no network.

It has not yet been tried with a real provider's servers: that needs an
account, and a Pi on a network.
