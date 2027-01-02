"""a sheet of the rides: look.py OUT.png [u] [full]"""
import sys
import paint
import rides
from kit import rgba
from PIL import Image
from multiprocessing import Pool


def one(a):
    r, u, full = a
    return rgba(r[1](u, full, 1).draw()[0])


if __name__ == "__main__":
    u, full = float(sys.argv[2]) if len(sys.argv) > 2 else .2, len(sys.argv) < 4 or sys.argv[3] == "1"
    L = rides.RIDES
    if len(sys.argv) > 4:
        L = [r for r in L if r[0] in sys.argv[4].split(",")]
    with Pool(1) as p:
        P = p.map(one, [(r, u, full) for r in L])
    cols = 5
    out = Image.new("RGB", (cols * 150, -(-len(P) // cols) * 150), (80, 148, 68))
    for i, q in enumerate(P):
        out.paste(q, (i % cols * 150 + 75 - q.width // 2, i // cols * 150 + 146 - q.height), q)
    out.resize((out.width * 2, out.height * 2), 0).save(sys.argv[1])
