# Speaking aloud (0.80)

Ninefold has a voice of its own: a small formant synthesizer, in the
style of the talking home computers of the 1980s. All of the code, rules
and voices are original. It is not Apple's Speech Manager or MacinTalk,
contains nothing from them, and Mac programs that call the Speech Manager
do not find it.

## Using it

**Parrot** (in Applications) says what you type, a text file, the
clipboard, the time, or one of its jokes. It also has the settings:

| Setting | In `ninefold/settings.txt` | |
|---|---|---|
| Voice | `speech.voice` | Norbert, Beryl, Pip, Rusty, Hush (a whisper) or Zorp (a robot) |
| Speed | `speech.rate` | percent, 50 to 250 |
| Read alerts aloud | `speech.alerts` | an alert's words, when it appears |
| Say the hour | `speech.hours` | the time, on the hour |

In a text box, Enter (on the number pad) speaks; Return starts a new
line. If some words are selected, only those are spoken.

## How it works

`src/media/speech.c` works in two steps, with integer arithmetic only:

1. **Text to phonemes.** Numbers and symbols become words, words in
   capitals are spelt out, awkward words are looked up in
   a list, and spelling rules (`speech_rules.h`) deal with the rest.
2. **Phonemes to sound.** A buzz (the voice) and a hiss (the breath) go
   through resonators tuned as a mouth would be for each phoneme, sliding
   from one to the next, with a pitch that falls at a full stop and rises
   at a question mark. The result is 8-bit sound at 22,050 Hz.

`src/toolbox/speak.c` does this on a thread and plays the result on a
Sound Manager channel, so programs carry on meanwhile.

## For native programs

`#include "speak.h"` comes with `ninefold.h`:

```c
NFSpeak("Hello there.", -1, 0);     /* the voice and speed in the settings */
if (NFSpeechBusy())
    NFStopSpeech();
```

One thing is said at a time; saying something new cuts off the old. A
piece may be 1,000 characters long: Parrot shows how to say more.

## How well it does

- Of 1,500 words from the CMU Pronouncing Dictionary, 76% come out
  exactly as the dictionary has them; 5.9% of all phonemes differ.
- A speech recogniser (PocketSphinx) listening to 61 words in sentences
  got 45 of them right from Norbert and Rusty, 39 from Beryl, 31 from Pip
  and Hush, and 21 from Zorp. A person who can see the text does better.
- `make test` checks the phonemes of a few words, each voice's loudness
  and length, and 4,000 pieces of random text.

QEMU has no sound output here, so the voice has been heard only as files
made by the same code, not yet from a Raspberry Pi's HDMI.
