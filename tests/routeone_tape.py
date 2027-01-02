#!/usr/bin/env python3
"""Route One's voice and songs, played by the game's own code through the Sound Manager, against what ffmpeg reads."""
import os, re, shutil, subprocess, sys
try:
    import numpy as np
except ImportError:
    np = None
if not np or not shutil.which('ffmpeg'):
    print('(ffmpeg or numpy missing: Route One\'s recordings were not tested)'); sys.exit(0)
R = 'apps/routeone/'; B = 'build/tests/'; D = B + 'routeone_tape/'
os.makedirs(D, exist_ok=True)
s = open(R + 'routeone.c').read()
a = s.index('static struct tape_'); open(B + 'routeone_tape.h', 'w').write(s[a:s.index('static void speak(int v)')])
subprocess.run(['gcc', '-std=gnu11', '-O1', '-g', '-w', '-fsanitize=address,undefined', '-Isrc/include', '-Isrc', '-I.', 'tests/host/test_routeone_tape.c',
                'src/toolbox/sound.c', 'src/drivers/iec958.c', 'src/toolbox/memory.c', 'src/toolbox/resource.c', '-o', B + 'test_routeone_tape'], check=True)
g = open(R + 'voices.gen.h').read()
files = [(base + i, '%s/%s.mp3' % (d, n)) for base, w, d in ((200, 'voice', 'voice'), (300, 'songs', 'songs')) for i, n in enumerate(re.search(w + r': (.*?) \*/', g)[1].split())]
for i, f in files:
    open(D + '%d.mp3' % i, 'wb').write(open(R + f, 'rb').read())
subprocess.run([B + 'test_routeone_tape', D, D], check=True, env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0'))
bad = 0; worst = 1
for i, f in files:
    x = np.fromfile(D + '%d.raw' % i, '<i2').astype(float)
    y = np.frombuffer(subprocess.run(['ffmpeg', '-v', 'error', '-i', R + f, '-f', 's16le', '-ac', '1', '-ar', '44100', '-'], capture_output=True, check=True).stdout, '<i2').astype(float)
    n = 1 << 21; c = np.fft.irfft(np.fft.rfft(x, n) * np.conj(np.fft.rfft(y, n))); k = int(np.argmax(c)); k -= n if k > n // 2 else 0
    u, v = (x[k:], y) if k >= 0 else (x, y[-k:]); m = min(len(u), len(v)); low = 1
    for t in range(0, m - 8820, 8820):          # every fifth of a second has to match
        p, q = u[t:t + 8820], v[t:t + 8820]
        if (q ** 2).mean() > 300 ** 2: low = min(low, (p * q).sum() / (np.sqrt((p * p).sum() * (q * q).sum()) + 1))
    worst = min(worst, low); lost = (len(v) - m) / 44100
    if low < .9 or lost > .1 or abs(k) > 2000:
        bad += 1; print('BAD', f, 'match %.3f' % low, 'cut by %.2f s' % lost, 'late by', k)
print('routeone_tape: %d recordings, %d bad; the worst moment matches %.3f' % (len(files), bad, worst)); sys.exit(bad > 0)
