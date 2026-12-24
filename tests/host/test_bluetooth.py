"""Ninefold's Bluetooth against somebody else's: a headset made of Google's
bumble (Apache 2.0; pip install bumble), behind two chips that are not there.

    BUMBLE=venv/bin/python make test-bluetooth

The first chip stands in for the Pi 400's: bumble's own, with what it has not
got added here: the makers' commands for loading its firmware, searching, and
putting a link in code."""
import array, asyncio, math, subprocess, sys, tempfile, os
from bumble import hci, controller as ctl, link as lnk, avdtp, a2dp, avctp, avc, avrcp, core, l2cap
from bumble.device import Device, DeviceConfiguration
from bumble.transport.common import PacketParser
from bumble.pairing import PairingConfig
from bumble.host import Host

HOST = sys.argv[1] if len(sys.argv) > 1 else ''
PI, EAR = 'AA:BB:CC:DD:EE:01/P', 'AA:BB:CC:DD:EE:02/P'
failures = checks = 0


def check(ok, what):
    global failures, checks
    checks += 1
    if not ok:
        failures += 1
        print('  FAILED:', what)


class Chip(ctl.Controller):
    """With a search, codes and the makers' commands."""
    acl_data_packet_length = 1021
    total_num_acl_data_packets = 8
    patched, asked, others, forgotten = 0, None, (), False

    def __init__(self, *a, **k):
        super().__init__(*a, **k)
        self.keys = []

    def complete(self, op, data=b'\0'):
        self.hci_sink.on_packet(bytes([4, 0x0e, 3 + len(data), 1, op & 255, op >> 8]) + data)

    def on_packet(self, packet):
        if packet[0] == 1:
            op, p = packet[1] | packet[2] << 8, packet[4:]
            if op >> 10 == 0x3f:
                self.patched += 1
                if op == 0xfc01:
                    self.asked = p
                return self.complete(op)
            if op in (0x0c18, 0x0c45, 0x080f):
                return self.complete(op)
            if op == 0x0401:
                self.hci_sink.on_packet(bytes([4, 0x0f, 4, 0, 1, 1, 4]))
                asyncio.get_running_loop().create_task(self.search())
                return
            if op == 0x0402:
                self.searching = False
                return self.complete(op)
            if op == 0x0411:                            # a real chip asks its computer for the key first
                h = p[0] | p[1] << 8
                self.proving = packet, self.find_classic_connection_by_handle(h).peer_address
                self.hci_sink.on_packet(bytes([4, 0x0f, 4, 0, 1, 0x11, 4]))
                self.hci_sink.on_packet(bytes([4, 0x17, 6]) + bytes(self.proving[1])[:6])
                return
            if op == 0x040b:
                self.complete(op, b'\0' + p[:6])
                self.keys.append(p[6:22])
                h = self.proving[0][4:6]
                self.hci_sink.on_packet(bytes([4, 6, 3, 6 if self.forgotten else 0]) + h)
                self.forgotten = False
                return
            if op == 0x040c:
                self.complete(op, b'\0' + p[:6])
                return super().on_packet(self.proving[0])
            if op == 0x0419:
                for a, cod, name in self.others:
                    if bytes(hci.Address(a))[:6] == p[:6] and a != EAR:
                        self.hci_sink.on_packet(bytes([4, 0x0f, 4, 0, 1, 0x19, 4]))
                        self.hci_sink.on_packet(bytes([4, 7, 255, 0]) + p[:6] + name.encode().ljust(248, b'\0'))
                        return
            if op == 0x0413:
                self.hci_sink.on_packet(bytes([4, 0x0f, 4, 0, 1, 0x13, 4]))
                h = p[0] | p[1] << 8
                me = self.find_classic_connection_by_handle(h)
                self.hci_sink.on_packet(bytes([4, 0x08, 4, 0, p[0], p[1], 1]))
                other = self.link.find_classic_controller(me.peer_address)
                back = other.classic_connections[self.public_address].handle
                other.hci_sink.on_packet(bytes([4, 0x08, 4, 0, back & 255, back >> 8, 1]))
                return
        super().on_packet(packet)

    async def search(self):
        self.searching = True
        for i, (addr, cod, name) in enumerate(self.others):
            await asyncio.sleep(0.05)
            a = bytes(hci.Address(addr))[:6]
            if i % 3 == 0:                              # with its name
                eir = bytes([len(name) + 1, 9]) + name.encode()
                b = bytes([1]) + a + bytes([1, 0]) + cod.to_bytes(3, 'little') + b'\x34\x12' + b'\xc8' + eir.ljust(240, b'\0')
                self.hci_sink.on_packet(bytes([4, 0x2f, len(b)]) + b)
            elif i % 3 == 1:                            # with a strength
                b = bytes([1]) + a + bytes([1, 0]) + cod.to_bytes(3, 'little') + b'\x34\x12' + b'\xc0'
                self.hci_sink.on_packet(bytes([4, 0x22, len(b)]) + b)
            else:
                b = bytes([1]) + a + bytes([1, 0, 0]) + cod.to_bytes(3, 'little') + b'\x34\x12'
                self.hci_sink.on_packet(bytes([4, 0x02, len(b)]) + b)
        await asyncio.sleep(0.2)
        if self.searching:
            self.hci_sink.on_packet(bytes([4, 1, 1, 0]))


class ToWire:
    def __init__(self, w): self.w = w
    def on_packet(self, p): self.w.write(p)


class Pipe:
    """Between a chip and bumble's own host, in this program."""
    def __init__(self): self.sink = None
    def set_packet_sink(self, s): self.sink = s
    def on_packet(self, p): asyncio.get_running_loop().call_soon(self.sink.on_packet, p)


class Ninefold:
    """The program under test."""
    def __init__(self): self.lines, self.new = [], asyncio.Event()

    async def start(self, link, hcd, others=()):
        async def wire(r, w):
            self.chip = chip = Chip('pi', host_sink=ToWire(w), link=link, public_address=PI)
            chip.others = others
            parser = PacketParser(chip)
            while data := await r.read(4096):
                parser.feed_data(data)
        self.server = await asyncio.start_server(wire, '127.0.0.1', 0)
        port = self.server.sockets[0].getsockname()[1]
        self.p = await asyncio.create_subprocess_exec(HOST, str(port), hcd, stdin=-1, stdout=-1)
        self.reader = asyncio.create_task(self.read())
        return self

    async def read(self):
        while line := await self.p.stdout.readline():
            self.lines.append(line.decode(errors='replace').strip())
            if os.environ.get('V'): print('   ', self.lines[-1])
            self.new.set()

    def say(self, s): self.p.stdin.write((s + '\n').encode())

    async def until(self, begins, after=0, seconds=8):
        try:
            async with asyncio.timeout(seconds):
                while True:
                    for i, l in enumerate(self.lines[after:]):
                        if l.startswith(begins):
                            return after + i + 1
                    self.new.clear()
                    await self.new.wait()
        except TimeoutError:
            print('  never came:', begins, '| last:', self.lines[-4:])
            return 0

    async def end(self):
        self.say('q')
        await asyncio.wait_for(self.p.wait(), 5)
        await self.reader
        check(self.p.returncode == 0, 'it ended well')
        self.server.close()
        sent, late, lost = (int(x) for x in self.lines[-1].split()[1::2])
        return sent, late, lost


class Ear:
    """The headset."""
    def __init__(self): self.sbc, self.packets, self.configured, self.streams = b'', [], None, 0

    async def start(self, link, pool=53, player=True):
        up, down = Pipe(), Pipe()
        self.chip = Chip('ear', host_sink=up, link=link, public_address=EAR)
        self.chip.others = ()
        down.set_packet_sink(self.chip)
        c = DeviceConfiguration(name='Tin Ear', class_of_device=0x240414, classic_enabled=True, le_enabled=False, address=hci.Address(EAR))
        self.device = d = Device.from_config_with_hci(c, up, down)
        d.pairing_config_factory = lambda connection: PairingConfig(mitm=False)
        await d.power_on()
        await d.set_discoverable(True)
        await d.set_connectable(True)
        d.on('connection', self.connected)
        if player:
            S = a2dp.SbcMediaCodecInformation
            self.caps = avdtp.MediaCodecCapabilities(
                media_type=avdtp.AVDTP_AUDIO_MEDIA_TYPE, media_codec_type=a2dp.A2DP_SBC_CODEC_TYPE,
                media_codec_information=S(sampling_frequency=S.SamplingFrequency(15), channel_mode=S.ChannelMode(15), block_length=S.BlockLength(15),
                                          subbands=S.Subbands(3), allocation_method=S.AllocationMethod(3), minimum_bitpool_value=2, maximum_bitpool_value=pool))
            avdtp.Listener.for_device(d).on('connection', self.sound)
        return self

    def connected(self, c): self.connection = c

    def sound(self, protocol):
        self.protocol = protocol
        s = self.sink = protocol.add_sink(self.caps)
        s.on('configuration', lambda: setattr(self, 'configured', s.configuration))
        s.on('start', lambda: setattr(self, 'streams', self.streams + 1))
        s.on('rtp_packet', self.packet)

    def packet(self, p):
        self.packets.append((asyncio.get_running_loop().time(), p.sequence_number, p.timestamp, p.payload[0]))
        self.sbc += p.payload[1:]


def pitch(samples, hz):                     # how much of the sound is that note
    n = len(samples)
    a = sum(s * math.cos(2 * math.pi * hz * i / 44100) for i, s in enumerate(samples))
    b = sum(s * math.sin(2 * math.pi * hz * i / 44100) for i, s in enumerate(samples))
    return 2 * (a * a + b * b) / n / max(1, sum(s * s for s in samples))


async def headset(hcd):
    print('a headset: search, pair, play, rest, come back')
    link = lnk.LocalLink()
    ear = await Ear().start(link)
    others = [(EAR, 0x240414, 'Tin Ear'), ('01:02:03:04:05:06', 0x5a020c, 'A telephone'), ('01:02:03:04:05:07', 0x240418, 'Phones')]
    nf = await Ninefold().start(link, hcd, others)
    if not await nf.until('log bt: ready', seconds=15):
        sys.exit('it does not start')
    check(nf.chip.patched > 100 and nf.chip.asked == b'\x11\x22\x33\x44\x55\x66', 'the firmware and the address went in')
    check('speed 3000000' in nf.lines, 'at full speed')
    check(ear.device is not None and nf.chip.local_name == 'Ninefold', 'its name is told')
    nf.say('s 1')
    check(await nf.until('found AA:BB:CC:DD:EE:02 sound 1 name Tin Ear'.lower().replace('tin ear', 'Tin Ear')), 'the headset is found by name')
    check(await nf.until('found 01:02:03:04:05:06 sound 0'), 'a telephone is no headset')
    check(await nf.until('found 01:02:03:04:05:07 sound 1'), 'found without a strength')
    check(await nf.until('found 01:02:03:04:05:07 sound 1 name Phones'), 'and then asked for its name')
    k = len(nf.lines)
    nf.say('c aa:bb:cc:dd:ee:02')
    check(await nf.until('state 3', k), 'pairing')
    check(await nf.until('paired 1 aa:bb:cc:dd:ee:02=Tin Ear', k), 'the key is kept')
    check(await nf.until('state 5', k), 'ready for sound')
    check(ear.streams == 0, 'silence is not sent')
    nf.say('t 1')
    check(await nf.until('state 6', k), 'playing')
    began = len(ear.packets)
    await asyncio.sleep(4)
    n = len(ear.packets) - began
    p = ear.packets
    each = p[0][3]
    check(all(b[1] == (a[1] + 1) & 65535 and b[2] - a[2] == 128 * each for a, b in zip(p, p[1:])), 'nothing missing or out of order')
    check(abs(n * each * 128 / 44100 - 4) < 0.15, f'as fast as it is played ({n * each * 128 / 44100:.2f} s in 4)')
    gaps = [b[0] - a[0] for a, b in zip(p[20:], p[21:])]
    check(max(gaps) < 0.08, f'evenly ({max(gaps):.3f} s at most)')
    with tempfile.TemporaryDirectory() as t:
        open(t + '/a.sbc', 'wb').write(ear.sbc)
        subprocess.run(['ffmpeg', '-v', 'error', '-f', 'sbc', '-i', t + '/a.sbc', '-f', 's16le', t + '/a.raw'], check=True)
        pcm = array.array('h', open(t + '/a.raw', 'rb').read())
    left, right = pcm[88200:88200 + 17640:2], pcm[88201:88201 + 17640:2]
    check(pitch(left, 440) > 0.98 and pitch(right, 1000) > 0.98, f'and it is what was played ({pitch(left, 440):.3f}, {pitch(right, 1000):.3f})')
    # it wants a rest, and the sound goes on by itself afterwards
    s = ear.streams
    k = len(nf.lines)
    await ear.sink.stream.stop()
    k = await nf.until('state 5', k)
    check(await nf.until('state 6', k), 'it plays again after a rest')
    # its buttons
    buttons = avrcp.Protocol()
    await buttons.connect(ear.connection)
    for key in (avc.PassThroughFrame.OperationId.VOLUME_UP, avc.PassThroughFrame.OperationId.PAUSE):
        r = await asyncio.wait_for(buttons.send_key_event(key, True), 5)
        check(r.response == avc.ResponseFrame.ResponseCode.ACCEPTED, 'a button is taken')
        await asyncio.wait_for(buttons.send_key_event(key, False), 5)
    check(nf.lines.count('button 41') == 1 and nf.lines.count('button 46') == 1, 'once each')
    from bumble.sdp import Client
    sdp = Client(ear.connection)
    await sdp.connect()
    cards = await sdp.search_attributes([core.BT_L2CAP_PROTOCOL_ID], [(0, 0xffff)])
    check(len(cards) == 2 and all(len(c) == 4 for c in cards), 'our two cards can be read')
    check(await sdp.search_services([core.BT_AUDIO_SOURCE_SERVICE]) == [0x10001], 'and looked for')
    await sdp.disconnect()
    # hang up, and call again: the key is known now
    nf.say('d')
    k = await nf.until('state 1', len(nf.lines))
    await asyncio.sleep(0.5)
    k = len(nf.lines)
    nf.say('c aa:bb:cc:dd:ee:02')
    check(await nf.until('state 6', k), 'called again, and it plays')
    check(len(nf.chip.keys) == 1 and len(set(nf.chip.keys[0])) > 4 and 'state 3' not in ' '.join(nf.lines[k:]), 'with the key from before')
    # the headset goes away
    k = len(nf.lines)
    await ear.connection.disconnect()
    check(await nf.until('state 1', k), 'gone is noticed')
    # and comes back by itself
    await asyncio.sleep(0.3)
    k = len(nf.lines)
    c = await ear.device.connect(hci.Address(PI), transport=core.PhysicalTransport.BR_EDR)
    check(await nf.until('state 6', k, 12), 'it comes back by itself, and the sound with it')
    # it has forgotten us: paired anew without being asked
    k = len(nf.lines)
    nf.say('d')
    await nf.until('state 1', k)
    await asyncio.sleep(0.5)
    nf.chip.forgotten = True
    k = len(nf.lines)
    nf.say('c aa:bb:cc:dd:ee:02')
    check(await nf.until('state 6', k) and not nf.chip.forgotten, 'it forgot us: paired again')
    k = len(nf.lines)
    nf.say('f aa:bb:cc:dd:ee:02')
    check(await nf.until('paired 0', k), 'forgotten')
    await asyncio.sleep(0.5)
    sent, late, lost = await nf.end()
    print(f'  {sent} packets of {each} frames; {lost} frames lost')


async def oddities():
    print('things that go wrong')
    link = lnk.LocalLink()
    ear = await Ear().start(link, player=False)
    nf = await Ninefold().start(link, '/none')
    await nf.until('log bt: ready')
    nf.say('c aa:bb:cc:dd:ee:02')
    k = await nf.until('state 1 aa:bb:cc:dd:ee:02 searching 0 failure it does not play')
    check(k, 'no ears: said so')
    nf.say('c aa:bb:cc:dd:ee:77')
    check(await nf.until('state 1 aa:bb:cc:dd:ee:77', seconds=16), 'nobody there: said so')
    await nf.end()

    link = lnk.LocalLink()                      # a small, cheap speaker
    ear = await Ear().start(link, pool=31)
    nf = await Ninefold().start(link, '/none')
    await nf.until('log bt: ready')
    nf.say('t 1')
    nf.say('c aa:bb:cc:dd:ee:02')
    check(await nf.until('state 6'), 'a lesser speaker plays too')
    await asyncio.sleep(1)
    check(ear.sbc and ear.sbc[2] == 31, 'in the quality it can take')
    await nf.end()


async def main():
    import logging
    logging.basicConfig(level=logging.ERROR if os.environ.get("V") else logging.CRITICAL)
    with tempfile.NamedTemporaryFile(suffix='.hcd') as f:       # made up: a chip that is not there needs none
        for i in range(200):
            f.write(bytes([0x4c, 0xfc, 255 - i % 5]) + bytes(255 - i % 5))
        f.write(bytes([0x4e, 0xfc, 4, 255, 255, 255, 255]))
        f.flush()
        await headset(f.name)
    await oddities()
    print(f'test_bluetooth: {checks} checks, {failures} failures')


if __name__ == '__main__':
    asyncio.run(main())
    sys.exit(failures != 0)
