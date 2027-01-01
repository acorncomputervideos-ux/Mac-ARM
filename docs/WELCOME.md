# The welcome and the login screen

New in 1.9 (`src/ui/welcome.c`, original code, words and drawing).

## The first start

The first time Ninefold starts on a card (and once after the update to 1.9) it
has an opening: nine coloured tiles arrive one by one, fold together and become
the logo, with music written for it. Any key or click goes past it. Then Edwin
walks in and asks for:

1. **your name and a picture**, one of twelve;
2. **a password**, only if you want one, and a hint;
3. **a look**: one of the themes;
4. **the Wi-Fi**, when the computer has it and it isn't joined yet.

Then he shows you round the real desktop, a stop at a time. "Skip All" leaves
everything as it was. Help > Edwin Shows You Round does the tour again.

## Logging in

After that, each start begins with the login screen: the time, your name and
picture, and Edwin asleep on top of it. Without a password, a click or Return
lets you in. Restart and Shut Down are there too.

- **Special > Lock Screen** puts it up over everything; programs go on behind it.
- **Special > Log Out...** asks the programs to quit, closes the windows, and
  puts it up.
- **Indigo Menu > Settings > Login** changes the name, the picture, the password
  and when it is asked for: at each start, and after the screen saver or Sleep.

After three wrong tries it shows the hint. From the fifth on, it takes one try
every four seconds.

### A forgotten password

From another computer, put a file called `Forget Password.txt` in the card's
`ninefold` folder. What is in it doesn't matter. The next start takes the
password away, and then the file.

### What the password is worth

It keeps people away from the desktop. It does not scramble what is on the card:
anybody who can take the card out can read it on another computer (and could take
the password away as above). The password itself is never kept: `settings.txt`
has 16 random bytes and PBKDF2-HMAC-SHA1 of it with them, 10,000 times.

## Settings (`ninefold/settings.txt`)

| Key | What |
|---|---|
| `welcome` | the version that did the welcoming; take the line out to see it again |
| `user.name`, `user.picture`, `user.hint` | the name; 1 to 12; the hint |
| `user.password` | `1`, the salt and the key, in hexadecimal; empty: none |
| `login` | `on`: the login screen at each start (always, with a password) |
| `login.wake` | `on`: the password after the screen saver and Sleep |
| `sound.welcome` | `off`: no music |

## The music

`tools/welcomemusic.py` plays it with VECTOR's studio (`apps/vector/studio.py`,
which names the free recordings it is made of): 57 seconds, and it goes round
without a seam. The logo comes at its fifth bar. It is inside the kernel, as an
MP3, and is decoded while it plays.

## How it takes the screen

`gfx_front()` shows another picture instead of the back buffer, so programs can go
on drawing behind it; `em_deaf()` keeps every key and click from them, and
`em_tap()` hands those to the welcome. The desktop isn't shown before its owner
is there: the start-up screen stays until then.
