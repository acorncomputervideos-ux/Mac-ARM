"""The picture for a phone's Home Screen: tools/icons.py's drawing on a tile.
    python3 apps/pocketpost/icon.py          after a change to it: icon.png. Needs Pillow and numpy."""
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools"))
import icons  # noqa: E402

icons.SS, icons.M = 12, 384
c = icons.pocketpost_app()
a = np.stack([np.array(v) for v in (c.r, c.g, c.b, c.a)], -1).reshape(384, 384, 4)
i = Image.fromarray((np.concatenate([a[..., :3] / np.maximum(a[..., 3:], 1e-6), a[..., 3:]], -1).clip(0, 1) * 255).astype("u1"), "RGBA")
t = np.linspace(0, 1, 180)[:, None, None]
g = Image.fromarray((np.array([255, 255, 255]) * (1 - t) + np.array([222, 219, 246]) * t).repeat(180, 1).astype("u1")).convert("RGBA")
g.alpha_composite(i.resize((140, 140), Image.LANCZOS), (20, 20))
g.convert("RGB").save(os.path.join(HERE, "icon.png"), optimize=True)
