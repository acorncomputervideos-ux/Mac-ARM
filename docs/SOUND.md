# Sound (milestone 11)

Ninefold's Sound Manager is its own, written from the interfaces in
Retro68's Multiversal Interfaces (`SoundMgr.yaml`). It contains no Apple
code. It plays to the Pi 4 / Pi 400's HDMI output. **The HDMI audio driver
has not been tried on hardware yet**, because QEMU has no model of the
BCM2711's HDMI block or DMA. Everything above the driver is tested on the
host.

## What is there

| Part | Where | State |
|---|---|---|
| Sound Manager: channels, command queues, `'snd '` resources (format 1 and 2, standard and extended sound headers), square-wave notes, sampled sounds with rate conversion, volume, callbacks, double buffering | `src/toolbox/sound.c` | done; host test `test_sound` (sample-accurate mixing, queues, callbacks, double buffers) |
| Mixer: 44.1 kHz, 16-bit stereo, run in real time by a kernel thread | `src/kernel/audiohost.c` | done; mixes silently on boards with no output Ninefold drives (Pi 3, QEMU) |
| HDMI audio: IEC 958 subframes, DMA channel 4 into the HDMI MAI FIFO, N/CTS clock recovery, the audio infoframe | `src/drivers/hdmi_audio.c`, `src/drivers/iec958.c` | **written, untested on hardware**; the IEC 958 packing and N/CTS sums are host-tested |
| `SysBeep`: the alert sound chosen in the Sound control panel; the menu bar flashes when it can't be heard | `src/toolbox/dialogs.c` | done |
| Alert sounds Chime, Pluck, Tick, Drip and Bell: Ninefold's own, synthesised by `tools/sounds.py` | ROM `'snd '` 8192-8196 | done |
| 68k programs: the Sound Manager traps `$A801`-`$A807` and `_SoundDispatch` (`$A800`): version, channel and manager status, volumes, the beep state, double buffers, `GetSoundHeaderOffset` | `src/mac68k/soundtraps.inc` | done; a hand-assembled host test program |
| Native programs: the same calls (`Snd...`) through the call table, with native callbacks | `src/toolbox/sound.h` | done; Sonar uses it |
| Sound input, MACE compression, playing from files (`SndStartFilePlay`) | | not there: the calls return an error |

The Sound control panel (Indigo menu, Settings) chooses the alert sound, sets the
output and alert volumes and turns alert sounds on or off. The settings
are kept in `settings.txt` as `sound.alert`, `sound.volume`,
`sound.alertvolume` and `sound.alerts`.

## The HDMI driver

The register offsets and the order of the steps follow what Linux's GPL
vc4 HDMI and BCM2835 DMA drivers do (v6.6). The facts were checked line
by line and no code was copied. The header comment of
`src/drivers/hdmi_audio.c` names the files. The driver relies on two
things. First, the firmware must bring HDMI 0 up in HDMI mode, not DVI.
`boot/config.txt` sets `hdmi_drive=2` for this. Second, DMA channel 4
must be free. If audio doesn't start, the serial log says why, and the
Sound control panel shows "no HDMI sound".
