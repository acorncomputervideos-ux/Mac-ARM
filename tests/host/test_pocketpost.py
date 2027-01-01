#!/usr/bin/env python3
"""Pocket Post's web server with a phone that behaves, and ones that don't.
    test_pocketpost.py PROGRAM FOLDER"""
import json, os, random, shutil, socket, subprocess, sys, threading, time, urllib.parse
prog, root = sys.argv[1], sys.argv[2]
shutil.rmtree(root, ignore_errors=True); os.makedirs(root)
pf = root + '.port'
if os.path.exists(pf): os.remove(pf)
srv = subprocess.Popen([prog, root, pf]); t0 = time.time()
while not (os.path.exists(pf) and open(pf).read()):
    assert time.time() - t0 < 20 and srv.poll() is None; time.sleep(.02)
PORT = int(open(pf).read()); K = '/abcdefghjk'; checks = fails = 0
def check(ok, what):
    global checks, fails; checks += 1
    if not ok: fails += 1; print('failed:', what)
def raw(b, pieces=False, end=False):
    s = socket.create_connection(('127.0.0.1', PORT), 10); s.settimeout(30)
    try:
        if pieces:
            i = 0
            while i < len(b): n = random.randint(1, 1 + len(b) // 7); s.sendall(b[i:i + n]); i += n; time.sleep(.002)
        else: s.sendall(b)
        if end: s.close(); return b''
        r = b''
        while 1:
            d = s.recv(65536)
            if not d: break
            r += d
    except OSError: r = b''
    s.close(); return r
def ask(how, path, body=None, **kw):
    b = ('%s %s HTTP/1.1\r\nHost: x\r\nUser-Agent: iPhone\r\n%s\r\n' % (how, path, 'Content-Length: %d\r\n' % len(body) if body is not None else '')).encode() + (body or b'')
    r = raw(b, **kw); h, _, d = r.partition(b'\r\n\r\n'); h = h.decode('latin-1')
    return (int(h.split()[1]) if h else 0), h, d
def items(n=0): s, h, d = ask('GET', K + '/list?%d' % n); assert s == 200, h; return json.loads(d)
page = open('apps/pocketpost/page.html', 'rb').read()
for p in (K, K + '/', K.upper()): s, h, d = ask('GET', p, pieces=True); check(s == 200 and d == page, p)
for p in ('/', '/abcdefghj', '/abcdefghjj', '/abcdefghjkk', '/' + 'a' * 2000, '/list?0', K[:-1] + '%6b', '', '//..' + K, K + '/../x', K + '/get/99', K + '/get/1', K + '/other'):
    s, h, d = ask('GET', p); check(s == 404 and b'<form' not in d, 'nothing at ' + p[:40])
check(ask('PUT', K)[0] == 405, 'PUT'); check(ask('GET', K + 'x' * 4000)[0] in (431, 0), 'a long question'); check(ask('HEAD', K)[2] == b'', 'HEAD')
check(ask('POST', K + '/text')[0] == 411, 'no length')
d = items(); check(d['who'] == "Jo \"Café\"'s Ninefold" and d['items'] == [], 'an empty list')
say = 'say "Grüße" \\ <b>&amp; 😀\nsecond\tline'
got = []
w = threading.Thread(target=lambda: got.append((items(d['change']), time.time()))); w.start(); time.sleep(.3); check(not got, 'it waits')
t = time.time(); check(ask('POST', K + '/text', say.encode(), pieces=True)[0] == 200, 'words'); w.join(10)
check(got and got[0][1] - t < 2, 'and hears at once')
d = items(); check([(i['mine'], i['text']) for i in d['items']] == [(1, say[4:]), (0, say)], 'words both ways')
ask('POST', K + '/text', b'a\xff\xfe\xe2\x82b\x00\x07c\xc0\xafd'); check(items()['items'][0]['text'] == 'abcd', 'only whole letters')
check(ask('POST', K + '/text', b'x' * 4001)[0] == 413, 'too long'); check(ask('POST', K + '/text', b'"' * 4000)[0] == 200 and items()['items'][0]['text'] == '"' * 4000, 'exactly long enough')
# files, four at once, in all sorts of pieces
def up(name, n):
    b = random.randbytes(n); s, h, d = ask('POST', K + '/file?' + urllib.parse.quote(name, safe=''), b, pieces=n < 400000)
    check(s == 200 and open(os.path.join(root, name.replace('/', '_')), 'rb').read() == b, 'file %s, %d bytes' % (name, n))
T = [threading.Thread(target=up, args=a) for a in (('a.jpg', 300000), ('nothing.txt', 0), ('big.bin', 20000000), ('../../etc.txt', 5), ('one', 1), ('thirty.two', 32768), ('with space & more.pdf', 65537))]
[x.start() for x in T]; [x.join() for x in T]
check(ask('POST', K + '/file?x', b'', )[0] == 200, 'no bytes')
r = raw(('POST %s/file?huge HTTP/1.1\r\nContent-Length: 99999999999\r\n\r\n' % K).encode()); check(b' 507 ' in r[:20], 'no room')
raw(('POST %s/file?half HTTP/1.1\r\nContent-Length: 1000\r\n\r\nabc' % K).encode(), end=True); time.sleep(.3)
check(not [f for f in os.listdir(root) if f.startswith('Arriving') or f == 'half'], 'half a file is thrown away')
# and to the phone
open(os.path.join(root, 'pic.PNG'), 'wb').write(random.randbytes(3000000)); open(os.path.join(root, 'evil.html'), 'w').write('<script>')
for n in ('pic.PNG', 'evil.html', 'big.bin'): ask('POST', K + '/text', ('file ' + n).encode())
d = {i['name']: i for i in items()['items'] if i['mine']}
def down(n, more=''):
    s, h, b = ask('GET', K + '/get/%d%s' % (d[n]['id'], more)); check(s == 200 and b == open(os.path.join(root, n), 'rb').read(), 'down: ' + n); return h
T = [threading.Thread(target=down, args=('big.bin',)) for _ in range(3)]; [x.start() for x in T]
check('inline' in down('pic.PNG') and d['pic.PNG']['kind'] == 3, 'a picture shows'); check('attachment' in down('pic.PNG', '?'), 'or is kept')
h = down('evil.html'); check('attachment' in h and 'octet-stream' in h and 'nosniff' in h, 'a page is only kept'); [x.join() for x in T]
os.remove(os.path.join(root, 'evil.html')); check(ask('GET', K + '/get/%d' % d['evil.html']['id'])[0] == 404 and [i for i in items()['items'] if i['name'] == 'evil.html' and i['mine']][0]['gone'] == 1, 'gone')
for i in range(70): ask('POST', K + '/text', ('note %d ' % i).encode() + b'\x01"' * (i * 20))
d = items(); check(d['items'][0]['text'].startswith('note 69') and 10 < len(d['items']) <= 60, 'the newest sixty at most')
# nonsense
random.seed(5); good = ('POST %s/file?x.jpg HTTP/1.1\r\nHost: x\r\nContent-Length: 20\r\n\r\n01234567890123456789' % K).encode()
def junk():
    for _ in range(60):
        b = bytearray(good)
        for _ in range(random.randint(1, 6)): b[random.randrange(len(b))] = random.randrange(256)
        raw(bytes(b[:random.randint(1, len(b))]), end=True)
T = [threading.Thread(target=junk) for _ in range(4)]; [x.start() for x in T]; [x.join() for x in T]
for _ in range(20): socket.create_connection(('127.0.0.1', PORT)).close()
check(ask('GET', K)[0] == 200, 'still there')
ask('POST', K + '/text', b'quit')
try: srv.wait(20)
except subprocess.TimeoutExpired: srv.kill()
check(srv.returncode == 0, 'it ended well (%s)' % srv.returncode); os.remove(pf)
print('pocket post: %d checks, %d failed' % (checks, fails)); sys.exit(fails > 0)
