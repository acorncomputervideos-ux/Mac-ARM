"""PNG test pictures made by Pillow, with what each should look like."""
import os
import random
import sys

from PIL import Image, ImageDraw

out = sys.argv[1]
if len(sys.argv) > 2:                       # check: Pillow reads the files Ninefold wrote
    for n in open(out + "/list").read().split():
        im = Image.open(f"{out}/{n}.ours.png")
        im.load()
        want = open(f"{out}/{n}.rgb", "rb").read()
        assert im.mode == "RGB" and max(abs(a - b) for a, b in zip(im.tobytes(), want)) <= 1, n
    print("png: Pillow reads Ninefold's own files too")
    sys.exit()
os.makedirs(out, exist_ok=True)
random.seed(4)
base = Image.new("RGBA", (147, 91), (250, 240, 220, 255))
d = ImageDraw.Draw(base)
for i in range(30):
    x, y = random.randrange(147), random.randrange(91)
    d.ellipse([x, y, x + 30, y + 20], fill=tuple(random.randrange(256) for _ in range(4)))
names = []


def add(name, im, **kw):
    im.save(f"{out}/{name}.png", **kw)
    im = Image.open(f"{out}/{name}.png").convert("RGBA")
    flat = Image.alpha_composite(Image.new("RGBA", im.size, "white"), im).convert("RGB")
    open(f"{out}/{name}.rgb", "wb").write(flat.tobytes())
    open(f"{out}/{name}.a", "wb").write(im.getchannel("A").tobytes())
    names.append(name)


add("rgba", base)
add("rgb", base.convert("RGB"))
add("grey", base.convert("L"))
add("greya", base.convert("LA"))
add("one", base.convert("1"))
for bits in (1, 2, 4, 8):
    add(f"pal{bits}", base.convert("RGB").quantize(1 << bits), bits=bits)
add("stored", base.convert("RGB"), compress_level=0)
add("noise", Image.frombytes("RGB", (64, 64), random.randbytes(64 * 64 * 3)))
add("tiny", base.convert("RGB").crop((0, 0, 1, 1)))
open(out + "/list", "w").write("\n".join(names))
