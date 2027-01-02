import sys
import paint, stalls
from kit import rgba
from PIL import Image
P = [rgba(f(1).draw()[0]) for n, f in stalls.STALLS] + [rgba(stalls.booth().draw()[0])] + [rgba(stalls.car(k, y / 16, p / 16, 4).draw()[0]) for k in range(3) for y, p in ((0, 0), (2, 0), (4, 0), (4, 2), (6, 0), (8, 0), (12, -2), (0, 8))]
out = Image.new("RGB", (9 * 74, 5 * 74), (80, 148, 68))
for i, q in enumerate(P):
    out.paste(q, (i % 9 * 74 + 37 - q.width // 2, i // 9 * 74 + 70 - q.height), q)
out.resize((out.width * 2, out.height * 2), 0).save(sys.argv[1])
