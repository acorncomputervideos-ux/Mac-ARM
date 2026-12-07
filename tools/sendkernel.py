#!/usr/bin/env python3
"""Send a kernel to Ninefold's serial loader, then act as a serial console.

    sendkernel.py PORT build/kernel8.img [--baud 921600] [--no-monitor]

PORT is a serial device (macOS: /dev/cu.usbserial-XXXX, Linux:
/dev/ttyUSB0) or tcp:HOST:PORT for QEMU (-serial tcp::4555,server).

Start this, then power-cycle or reset the Pi. Every Ninefold boot prints
"NINEFOLD-LOADER-READY" and waits about a second; this tool answers with
the new kernel, which then replaces the one on the SD card for this boot
only (the card is not modified). No more SD card shuffling per build.

After the transfer the tool stays connected as a console: what the Pi
prints appears here, and your keystrokes go to the Pi (they drive the
desktop pointer: arrows / wasd, space = click). Quit with Ctrl-].

--baud switches the link for the transfer only (115200 is the default and
always works; most USB adapters manage 921600). Pure Python standard
library: no pyserial needed.
"""
import argparse, os, select, socket, struct, sys, termios, time, tty, zlib

READY = b"NINEFOLD-LOADER-READY"

class Port:
    def __init__(self, spec):
        self.sock = self.fd = None
        if spec.startswith("tcp:"):
            _, host, port = spec.split(":")
            self.sock = socket.create_connection((host, int(port)))
            self.sock.setblocking(False)
        else:
            self.fd = os.open(spec, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
            self.set_baud(115200)

    def fileno(self):
        return self.sock.fileno() if self.sock else self.fd

    def set_baud(self, baud):
        if self.sock:
            return                          # QEMU: speed is meaningless
        a = termios.tcgetattr(self.fd)
        a[0] = 0                            # iflag: raw
        a[1] = 0                            # oflag
        a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        a[3] = 0                            # lflag
        a[6][termios.VMIN], a[6][termios.VTIME] = 0, 0
        const = getattr(termios, "B%d" % baud, None)
        if const is not None:
            a[4] = a[5] = const
            termios.tcsetattr(self.fd, termios.TCSAFLUSH, a)
        elif sys.platform == "darwin":
            import fcntl
            a[4] = a[5] = termios.B9600
            termios.tcsetattr(self.fd, termios.TCSAFLUSH, a)
            IOSSIOSPEED = 0x80085402        # <IOKit/serial/ioss.h>
            fcntl.ioctl(self.fd, IOSSIOSPEED, struct.pack("L", baud))
        else:
            sys.exit("baud rate %d not supported on this system" % baud)

    def read(self, timeout):
        r, _, _ = select.select([self.fileno()], [], [], timeout)
        if not r:
            return b""
        try:
            data = self.sock.recv(4096) if self.sock else os.read(self.fd, 4096)
        except BlockingIOError:
            return b""
        if not data and self.sock:
            raise EOFError
        return data

    def write(self, data):
        view = memoryview(data)
        while view:
            select.select([], [self.fileno()], [])
            try:
                n = self.sock.send(view) if self.sock else os.write(self.fd, view)
            except BlockingIOError:
                continue
            view = view[n:]
        if self.fd is not None:
            termios.tcdrain(self.fd)

pending = b""          # bytes read past a token, shown by the console

def wait_for(port, token, timeout, echo=True):
    """Read until `token`; returns the text up to and including it."""
    global pending
    buf, end = pending, time.time() + timeout
    pending = b""
    while time.time() < end:
        if token in buf:
            i = buf.index(token) + len(token)
            buf, pending = buf[:i], buf[i:]
            return buf
        data = port.read(0.1)
        if data:
            if echo:
                sys.stdout.write(data.decode(errors="replace"))
                sys.stdout.flush()
            buf += data
    return None

def reply_line(port, timeout):
    """Next non-blank line from the loader ("OK", "GO" or "ERR ...")."""
    end = time.time() + timeout
    while time.time() < end:
        line = wait_for(port, b"\n", end - time.time(), echo=False)
        if line is None:
            return None
        if line.strip():
            return line.strip()
    return None

def monitor(port):
    print("\n--- console: Ctrl-] quits ---")
    stdin = sys.stdin.fileno()
    old = termios.tcgetattr(stdin) if os.isatty(stdin) else None
    try:
        if old:
            tty.setraw(stdin)
        if pending:
            os.write(sys.stdout.fileno(), pending.replace(b"\n", b"\r\n") if old else pending)
        while True:
            r, _, _ = select.select([port.fileno(), stdin], [], [])
            if port.fileno() in r:
                data = port.read(0)
                os.write(sys.stdout.fileno(), data.replace(b"\n", b"\r\n") if old else data)
            if stdin in r:
                k = os.read(stdin, 64)
                if not k or b"\x1d" in k:
                    break
                port.write(k)
    except EOFError:
        pass
    finally:
        if old:
            termios.tcsetattr(stdin, termios.TCSADRAIN, old)
    print("\n--- disconnected ---")

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("port")
    ap.add_argument("kernel")
    ap.add_argument("--baud", type=int, default=0, help="transfer speed (default: stay at 115200)")
    ap.add_argument("--no-monitor", action="store_true", help="exit after the transfer")
    ap.add_argument("--timeout", type=float, default=300, help="seconds to wait for the Pi")
    a = ap.parse_args()

    image = open(a.kernel, "rb").read()
    if not 0 < len(image) <= 16 << 20:
        sys.exit("kernel must be 1 byte .. 16 MB")
    crc = zlib.crc32(image) & 0xFFFFFFFF
    port = Port(a.port)
    print("Waiting for the Pi to boot (reset or power it on now)...")
    if wait_for(port, READY, a.timeout) is None:
        sys.exit("\nno NINEFOLD-LOADER-READY seen")
    port.write(b"NFLD" + struct.pack("<III", len(image), crc, a.baud if a.baud != 115200 else 0))
    reply = reply_line(port, 2)
    if reply != b"OK":
        sys.exit("\nloader refused: %r" % reply)
    if a.baud and a.baud != 115200:
        port.set_baud(a.baud)
        time.sleep(0.05)
    t0 = time.time()
    print("\nsending %s: %d bytes, crc32 %08x%s" % (a.kernel, len(image), crc,
          " at %d baud" % a.baud if a.baud else ""))
    chunk = 4096
    for off in range(0, len(image), chunk):
        port.write(image[off:off + chunk])
        done = min(off + chunk, len(image))
        sys.stdout.write("\r  %3d%%  %d KB" % (done * 100 // len(image), done >> 10))
        sys.stdout.flush()
    reply = reply_line(port, 5)
    if a.baud and a.baud != 115200:
        port.set_baud(115200)
    dt = time.time() - t0
    if reply != b"GO":
        sys.exit("\ntransfer failed: %r" % reply)
    print("\n  done in %.1f s (%.0f KB/s); new kernel starting\n" % (dt, len(image) / 1024 / max(dt, 1e-3)))
    if not a.no_monitor:
        monitor(port)

if __name__ == "__main__":
    main()
