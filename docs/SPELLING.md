# Spelling (0.97)

Foolscap, and letters you write in Letterbox, have a wavy red line under
words whose spelling is doubtful. The word being typed is left alone until
it is finished.

- **Right-click** the word (or Control-click it) for a menu of what it may
  have been meant to be. **Learn** adds it to the words you use; **Leave It
  for Now** accepts it until the computer restarts.
- In Foolscap, **Spelling > Next Doubtful Word** (Command-;) goes from one
  to the next; Return takes the first suggestion.
- **Spelling > British English** or **American English** is one setting for
  all programs. It is British until you choose, or American if you chose the
  U.S. keyboard. British takes both *-ise* and *-ize*.
- **Check As You Type** turns the lines off.

Capitals inside a word, words with figures, single letters, and web and mail
addresses are never doubted. It knows words, not sense: "their" for "there"
passes. The words are English only.

Learned words are in `ninefold/Preferences/My Words`, a word a line in the
Mac's letters: delete a line and restart to forget one.

## For programs

`sdk/ninefold.h` has `NFSpellGood`, `NFSpellSuggest`, `NFSpellLearn` and
`NFSpellEnglish` (`src/toolbox/spell.h`). `apps/common/spelling.h` draws the
line and shows the menu.

## The words

About 92,000, from SCOWL 2020.12.07 by Kevin Atkinson and others, whose
terms allow this with their notice: `third_party/words/COPYRIGHT.txt`, on the
card as `ninefold/Dictionary Copyright.txt`. `third_party/words/more.txt` is
our own few additions. `tools/mkwords.py` packs them into a 390 KB file,
`ninefold/Dictionary`; without it nothing is doubted. The code is original.

`tests/host/test_wordlist.c` looks up every word, tries 73 common slips (the
right word must be among the first three suggestions) and reads damaged lists.
