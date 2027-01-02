"""Must Be This Tall's colours: the drawing kit of Bedpan Alley with a few of
its ramps mixed again for out of doors. LAMP and NEON are the ones that stay
bright when the park gets dark."""
import os
import sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "bedpan"), os.path.join(HERE, "..", "..", "apps", "common"), os.path.join(HERE, "..", "..", "tools")]
import kit

new = dict(LINO=("SAND", "8c6c48 b08c5c ccac74 e0c890 f0e0b0 fcf4d4"), FLOOR=("LAMP", "b86420 e09830 f8c840 fce078 fef4b8 ffffff"),
           TILE=("WATER", "1c4c84 2868a4 3c88c0 5cacd4 90d0e8 d8f8fc"), ROSE=("NEON", "a02c84 d84498 f870a8 fc9cb8 fcccd0 ffffff"),
           MINT=("LIME", "2c5c2c 448c34 6cb43c 9cd44c c8ec70 ecfcb0"))
done = {}
for k, v in kit.RAMPS.items():
    n, c = new.get(k, (k, v))
    done[n] = c
kit.RAMPS.clear(), kit.RAMPS.update(done)
kit.NAMES[:] = list(done)
kit.C.clear(), kit.C.update({n: 1 + 6 * i for i, n in enumerate(kit.NAMES)})
kit.PAL[:] = [(0, 0, 0)] + [tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) for n in kit.NAMES for h in done[n].split()]
