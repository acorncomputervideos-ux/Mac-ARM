# Tin Cans: an instant messenger with AI friends

Added in 0.82 (`apps/tincans`; original code, characters, pictures and
sounds). A list of friends on the left, the talk on the right. Who plays the
friends is chosen in **Settings**:

| | What it is | Needs |
| --- | --- | --- |
| **A script** | Miss Index, Edwin, The Virus, Old Serif and Beep look for a word in what you typed and pick a line. **It is not AI.** | nothing |
| **Claude** | Anthropic's models, over the internet. The same friends get a description of who they are, and Claude itself is on the list too. | a network, and an API key (what you use is charged to its owner) |
| **A model of your own** | a server with [Ollama](https://ollama.com)'s `/api/chat` on your own network, such as a PC | its address and a model's name |

![Tin Cans, with Miss Index answering from the script](media/ninefold-tincans.png)

A green dot means an AI model is playing, amber a script, grey away. The line
under the name says the same in words.

## A key for Claude

1. Make one in the Claude Console, <https://platform.claude.com>.
2. The easy way: on another computer save it, alone, in a text file called
   `claude-key.txt` in the card's `ninefold` folder. Tin Cans reads it when
   it opens and chooses Claude. Or type or paste it in Settings.

The key is kept on the card **as it is, not locked** (`ninefold/Preferences/Tin
Cans`, and in your text file until you delete it). Anyone who has the card can
read it, so set a spending limit in the Console, and delete the key there if the
card is lost. Settings never shows it again, only its last four letters.

Models: Claude Opus 5.6 (the one chosen at first), Sonnet 5.6, or Haiku 5.5
for the least cost. Opus 5.6 needs an account with 30-day data retention. With
Opus and Sonnet, if the model declines a message the service may let another of
its models answer (`"fallbacks": "default"`).

## A model of your own

Address like `192.168.1.20:11434`, model like `llama3.2`. The server must
listen to other computers (`OLLAMA_HOST=0.0.0.0`). This goes over plain HTTP:
only for a network you trust. The first answer can take minutes while the model
loads; Tin Cans waits four.

## Things to do

- **New Friend** (⌘N): a name, who they are, how they talk, what they like,
  and a tin. Up to four. They need a service.
- **Twang the String** (⌘T) shakes the window, and they notice.
- **Read Aloud** speaks the answers, a voice for each friend.
- **Save Conversation** (File menu) writes the talk to a text file; Copy the Whole
  Conversation (Edit menu) takes it to another program.
- Escape or Stop ends an answer. Tab goes to the next friend. Clear This
  Conversation (⌘K) forgets it.
- Conversations are kept on the card, about 24,000 letters each; the oldest go
  first. With a service, all that is kept is sent each time, since that is how
  the model knows what was said.

## What goes where

What you type goes to the service you chose, and nowhere else; with the script
it stays on the computer. Text is Mac Roman here: letters it lacks arrive as `?`,
and common emoji as `:)`.

## How it is made

`talk.h` writes the requests and reads the streams (server-sent events, or a
line of JSON at a time), `wire.h` is the conversation with the network, a step
at a time, `friends.h` has the characters and the script, and `tincans.c` the
window. Claude goes over Ninefold's own TLS ([TLS.md](TLS.md)).

Tests: `test_talk` (requests, answers cut up in every way, 200,000 damaged
ones, the script) and `test_wire` (the same `wire.h` with Ninefold's TLS against
a pretend Claude and a pretend Ollama, including an impostor, who never gets the
key). **It has not yet talked to the real Claude service or a real Ollama
server**, nor on a real Pi: the emulator Ninefold is developed in has no network.
