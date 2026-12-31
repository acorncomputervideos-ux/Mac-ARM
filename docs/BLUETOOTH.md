# Bluetooth (1.7)

Headphones and speakers, over the Pi 400's own radio (the Pi 4's is the
same family). All of Ninefold's sound goes to them while they are
connected: the Jukebox, the games, the beeps.

**It has not been tried on a real Pi yet.** What it has been tried on is at
the end.

## Using it

**Bluetooth** in the Indigo menu, under Settings, or the loudspeaker in the Control Strip.

1. The first time, click **Get Firmware**. The chip needs a small program
   from its maker each time it is switched on. Its licence is not ours to
   give, so Ninefold does not carry it: it is fetched, once, from Raspberry
   Pi's `bluez-firmware`, over a secure connection, and kept only if it is
   exactly the file expected (SHA-256). `scripts/fetch-firmware.sh` fetches
   it too, for a new card.
2. Put the headphones in **pairing mode**: usually by holding their button
   until the light flashes.
3. **Look Again**, choose them, **Connect**.

After that they are remembered. Ninefold calls the last ones used when it
starts, and they may call Ninefold when they are switched on. Their volume
buttons move the volume on the screen. **Forget** takes them off the list.

What it does not do: microphones and calls, keyboards and mice, files,
Bluetooth Low Energy, and the better codecs some headphones have (the plain
one, SBC, is the one they must all have; it is used at its highest usual
quality, 328 kbit/s). Play and pause buttons are only noted in the log.
There is a delay of a fifth of a second or so, which headphones keep
themselves; music does not mind, a fast game may.

## Settings and files

| | |
|---|---|
| `bluetooth = on` or `off` | in `ninefold/settings.txt`; on if the firmware is there |
| `brcm/BCM4345C5.hcd`, `BCM4345C0.hcd` | the firmware, for the Pi 400 and the Pi 4 |
| `ninefold/bluetooth.txt` | what is paired. The keys in it are secrets: they let their holder pass for this computer |

## The serial console moves

The chip is on UART0, which the serial console uses. When Bluetooth starts,
the console goes on over the mini UART, on the same two pins at the same
speed. Without the firmware nothing moves.

## Inside

| | |
|---|---|
| `src/drivers/btuart.c` | the wire: UART0 on GPIO 30 to 33, 3 Mbit/s, both sides able to say "wait"; the chip's power through the firmware's GPIO expander |
| `src/bluetooth/bt.c` | the stack: HCI, pairing, L2CAP, SDP, AVDTP/A2DP as a source, AVRCP as a target. It knows nothing of the Pi |
| `src/bluetooth/sbc.c` | the SBC encoder, in whole numbers |
| `src/kernel/bthost.c` | the thread that runs it, and what is kept on the card |
| `src/ui/btfirm.c` | fetching the firmware |
| `src/ui/ctlpanels.c` | the control panel |

Written for Ninefold. The protocols are from the Bluetooth specifications.
The pins, the power line, and the order in which the chip takes its
firmware are facts read in Raspberry Pi's Linux (its device trees,
`btbcm.c`, `hci_bcm.c`); the encoder's tables were made from the formulas
and checked against FFmpeg's. No code was copied.

Only things that are paired may connect; links are always in code; pairing
happens only when Connect was clicked. Headphones have no screen, so nobody
can compare numbers while pairing: somebody near, listening at that very
moment with the right equipment, could come between. That is so for every
computer and every pair of headphones without a screen.

## How it was tested

* `test_sbc`: 20,000 frames of noise under the sanitizers. FFmpeg decodes
  what it makes with 56.6 dB between sound and noise; FFmpeg's own encoder
  has 56.8 at the same size.
* `test_bt_fuzz`: tens of thousands of wrong, cut short and mixed up packets.
* `test_bluetooth.py`: against Google's **bumble**, another make of
  Bluetooth, playing a headset: found, paired, played to for real, resting,
  its buttons, hung up, called again, coming back by itself, having
  forgotten us, being no headset at all, not being there.
  `BUMBLE=venv/bin/python make test` runs it.
* The whole of Ninefold in QEMU (`bluetooth = test` lets the emulated Pi 3
  have it), its UART joined to the same headset, with the real firmware
  file: 8.4 seconds of sound arrived in 8.4 seconds, with none missing.

Not tested: the real chip, the air, real headphones, and Wi-Fi and Bluetooth
at once, which share one aerial. If it does not work, `ninefold/log.txt` has
lines that begin with `bt:`.
