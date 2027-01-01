# Safety Net (1.9)

Backups of the start-up card on a USB stick, made by themselves, and the way
back. Original code: `src/kernel/backup.c` (the work), `src/toolbox/nfsafety.c`
(the calls, in `nfsys.h`) and `apps/safetynet` (the window).

## On the stick

    Safety Net/About Safety Net.txt        marks the stick
    Safety Net/Last Backup.txt             when it was last up to date
    Safety Net/Latest/...                  the card as it is now: plain files
    Safety Net/Days/2026-12-31 20.51.30/
        Files/...                          what that backup replaced or removed
        Changes.txt                        what it added (+), changed (*), removed (-)

Any computer can read all of it. The card as it was after one backup is
`Latest`, less what later ones added, with what they set aside put back.

- A file is the same if its size and time are; if only the time differs, its
  bytes are compared. There is no index to go wrong.
- A new version is written beside the old one, the old one is moved to `Days`,
  and then the new one takes its place: a power cut leaves both whole.
- Every backup of the last day is kept, one a day for two months, then one a
  month; two backups are merged without losing any other day. When the stick
  is full the oldest goes.
- `settings.txt` and the like change all day: alone they make no new day.

## What is kept

All of the card but: the Bin, the files the Pi starts from, the system itself
and `Applications` (an update or Corner Shop brings those; "Applications Too"
in the Backups menu keeps them as well). Preferences and saved passwords are
kept, in the clear, as they are on the card: the stick should live somewhere
safe.

"Use This Stick" is the owner's word that Ninefold may write to it
(`ninefold/allow-writes` is made there). FAT32 only.

## Putting back

What is there now and differs is renamed "Name (replaced)", except in the
`ninefold` folder, where it is replaced. Newer files are left alone. If
settings came back they count after a restart; until then the ones in memory
are not saved over them.

If Ninefold won't start at all, [Rescue](RESCUE.md) can put a day back before the
desktop comes up.

## Tests

`tests/host/test_backup.c` changes a card at random for some 150 backups,
hours to weeks apart, some cut short, and then compares every one still kept
with what the card was like; then puts all of it back on an empty card, fills
the stick, and pulls it out in the middle. Not tried by the author with a real
stick. (`safety.any = on` in the settings lets it use any FAT32 volume, for
trying it in an emulator.)
