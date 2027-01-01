# Network (milestones 11 and 13)

Ninefold has its own TCP/IP stack (`src/net/net.c`) with Ethernet, ARP,
IPv4, ICMP echo, UDP, TCP, a DHCP client and a DNS resolver. It is
original code written from the RFCs. It is **not** lwIP. PowerPC
applications reach it through Ninefold's own Open Transport calls (0.54;
[PPC.md](PPC.md#open-transport-054)), which are not Apple's Open Transport,
and 68k applications through Ninefold's own MacTCP driver (0.55;
[MAC68K.md](MAC68K.md#mactcp-055)), which is not Apple's MacTCP.

| Part | Where | State |
|---|---|---|
| TCP/IP stack | `src/net/net.c` | done; host test `test_net` (with random damaged packets) |
| virtio-net, for testing | `tests/net-virt` | `make test-net`: DHCP, DNS, ping and TCP both ways against QEMU's user network |
| GENET Ethernet (Pi 4 / Pi 400) with its PHY | `src/drivers/genet.c` | **works on a real Pi 400** (0.49.1): DHCP, DNS and Ninefold Navigator over it |
| Pi 3 Ethernet (LAN9514 on USB) | | no driver; the Network panel says so |
| Kernel network thread: link watching, DHCP or a fixed address from `settings.txt` | `src/kernel/nethost.c` | done |
| Network control panel: state, hardware address, DHCP or a fixed address, router and DNS, applied at once | `src/ui/ctlpanels.c` | done |
| Native programs: `Net...` calls (information, address parsing, DNS, ping, TCP client and server, UDP) | `src/toolbox/nfnet.h` | done; connections belong to the program and close when it quits; Sonar uses them |
| PowerPC programs: Open Transport's calls (TCP and UDP endpoints, notifiers, names) | `src/mac68k/opentransport.inc` | done (0.54); host test over a made-up network; Wire uses them. Not yet tried on a real Pi |
| 68k programs: MacTCP's `.IPP` driver (TCP streams, synchronous and asynchronous, ASRs) | `src/mac68k/mactcp.inc` | done (0.55); host test over the made-up network; Relay uses it. No UDP and no name resolver (`dnr.c`): the Multiversal Interfaces don't describe them. Not yet tried on a real Pi ([MAC68K.md](MAC68K.md#mactcp-055)) |
| 68k programs: Open Transport | `src/mac68k/opentransport.inc`, `sdk68k/otglue68k.c` | done (0.58) for programs built from source with Ninefold's glue (`tools/libglue68.py`), which passes each call to Ninefold through `_Control`; the 68k Wire passes the same host test as the PowerPC one. Programs linked with Apple's own 68k Open Transport libraries don't work: those reach the system through private entry points that were never published ([MAC68K.md](MAC68K.md#open-transport-058)). Not yet tried on a real Pi |

## Settings

`ninefold/settings.txt` on the boot card holds the network settings.
The Network control panel writes them too.

    net.ip = dhcp            # or an address, such as 192.168.1.20
    net.mask = 255.255.255.0
    net.router = 192.168.1.1
    net.dns = 192.168.1.1

## Sonar

`apps/sonar` is a native sample. Type a host name or an address and press
Return. Sonar looks the name up, pings it four times a second apart, and
plays a tone for each reply: the quicker the reply, the higher the tone.

![Sonar on QEMU's Pi 3, which has no Ethernet driver](media/ninefold-m11-sonar.png)

## Ninefold Navigator

`apps/browser` reads web pages over plain HTTP with the same calls
(`NetLookup`, `NetTCPConnect`, `NetTCPSend`, `NetTCPReceive`). It is on
the desktop. See [BROWSER.md](BROWSER.md). There is no HTTPS: Ninefold
has no TLS yet.

## Wi-Fi

Milestone 13 adds Wi-Fi for the Pi 400 and the Pi 4. It is **written and
tested against a simulated chip only, not yet on a real Pi 400**: the
first run on hardware may well need fixes, and the serial log says what
each step did.

![The Wi-Fi control panel on QEMU's Pi 3, which has no Wi-Fi driver](media/ninefold-m13-wifi.png)

| Part | Where | State |
|---|---|---|
| SDIO host: the BCM2711's Arasan controller at `0x7E300000`, GPIO 34–39, WL_ON through the firmware's GPIO expander, CMD5/3/7, a 4-bit bus at 25 MHz, CMD52 and CMD53 | `src/drivers/sdio.c` | **written, untested on hardware** |
| Chip driver for the CYW43456 (Pi 400) and CYW43455 (Pi 4): backplane access, finding the cores, loading the firmware and NVRAM, clocks, SDPCM frames and credits, BCDC control messages, events, scanning, joining, data | `src/drivers/cyw43.c` | **written, untested on hardware**; host test `test_wifi` |
| SHA-1, HMAC-SHA1, PBKDF2: the WPA2 key from the password | `src/net/sha1.c` | done; checked against Python's `hashlib` and the IEEE 802.11i example |
| The WPA2 four-way handshake and group key: Ninefold's own, since the chip's firmware may lack one (0.994) | `src/net/wpa.c` | **untested on hardware**; host test `test_wifi` with published and computed vectors |
| Kernel side: loading the firmware from the card, choosing Ethernet or Wi-Fi, joining again after a drop | `src/kernel/nethost.c` | done |
| Wi-Fi control panel (Indigo menu → Settings → Wi-Fi): scan, a list of networks with security, channel and signal, join, disconnect | `src/ui/ctlpanels.c` | done |

**What is original and what is not.** All of the code above is
Ninefold's own. The facts it rests on (register addresses, command
numbers, the frame and message layouts) were read from public sources:
the SD and SDIO Simplified Specifications, the BCM2711 documentation,
the Raspberry Pi device tree, and, for the chip's protocol, the Linux
`brcmfmac` driver and Raspberry Pi's `cyw43-driver`, read for facts
only. No code was copied from them. The chip's **firmware is not
Ninefold's**: it is Cypress's (for the 43455) and Synaptics' (for the
43456), runs on the chip itself, and is not stored in this repository.

### Firmware

`scripts/fetch-firmware.sh` downloads into `firmware/brcm/`, from
Raspberry Pi's `firmware-nonfree` package:

    brcmfmac43456-sdio.bin  .txt  .clm_blob    # Pi 400
    brcmfmac43455-sdio.bin  .txt  .clm_blob    # Pi 4
    COPYRIGHT                                  # the licences they come under

`make install` copies them to `brcm/` on the card. Without them Ninefold
starts as usual and the Wi-Fi panel says that the firmware is missing.

### Settings

    wifi.ssid = My Network
    wifi.password = correct horse battery

The panel writes these when a join is asked for, and Ninefold joins that
network at start-up and again (every 30 seconds) if it drops. Disconnect
clears `wifi.ssid`. **The password is kept in plain text** in
`ninefold/settings.txt`, so anyone with the card can read it. A 64-digit
hex key can be given in place of a password.

While an Ethernet cable is in, Ninefold uses Ethernet; otherwise it uses
Wi-Fi once joined. The `net.*` settings (DHCP or a fixed address) apply
to whichever is in use.

### If it will not join

The panel gives the reason in full on its bottom line. `ninefold/log.txt` on
the card has the steps; since 0.994 it is saved again whenever there is news
of the Wi-Fi.

### Limits

- Open and WPA2-Personal (and WPA/WPA2 mixed) networks only. WEP,
  WPA3-only and enterprise (802.1X) networks are not supported, and the
  panel says so.
- Hidden networks are not listed; type the name to join one.
- Polling, not interrupts; no frame aggregation (glom); 25 MHz, not
  50 MHz. Fast enough for Ninefold's uses, not for speed.
- No power saving: the chip stays fully awake.
- The Pi 3's Wi-Fi chip (CYW43438) is not supported; the panel says
  "no Wi-Fi driver for this board", as in the picture above.

### Testing

`make test` runs `test_wifi`, which drives the real driver against a
simulated CYW43456: its SDIO registers, backplane, cores and RAM, and a
scripted firmware that checks the loaded image and NVRAM, answers
control messages, reports a scan of five networks, accepts or refuses
joins by checking the WPA2 key, and passes data both ways. It also
checks the hash test vectors, missing firmware, and 3000 damaged frames.
The simulation is built from the same reading of the sources as the
driver, so it cannot catch a fact misread in both; only hardware can.
