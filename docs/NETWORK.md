# Network (milestone 11)

Ninefold has its own TCP/IP stack (`src/net/net.c`) with Ethernet, ARP,
IPv4, ICMP echo, UDP, TCP, a DHCP client and a DNS resolver. It is
original code written from the RFCs. It is **not** lwIP, and there is no
Open Transport.

| Part | Where | State |
|---|---|---|
| TCP/IP stack | `src/net/net.c` | done; host test `test_net` (with random damaged packets) |
| virtio-net, for testing | `tests/net-virt` | `make test-net`: DHCP, DNS, ping and TCP both ways against QEMU's user network |
| GENET Ethernet (Pi 4 / Pi 400) with its PHY | `src/drivers/genet.c` | **written, untested on hardware**; the ring set-up was checked against U-Boot's driver |
| Pi 3 Ethernet (LAN9514 on USB) | | no driver; the Network panel says so |
| Kernel network thread: link watching, DHCP or a fixed address from `settings.txt` | `src/kernel/nethost.c` | done |
| Network control panel: state, hardware address, DHCP or a fixed address, router and DNS, applied at once | `src/ui/ctlpanels.c` | done |
| Native programs: `Net...` calls (information, address parsing, DNS, ping, TCP client and server, UDP) | `src/toolbox/nfnet.h` | done; connections belong to the program and close when it quits; Sonar uses them |
| 68k programs: MacTCP or Open Transport | | **not yet**. The MacTCP resolver is not described in the Multiversal Interfaces, which are Ninefold's only source for Apple's interfaces |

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
