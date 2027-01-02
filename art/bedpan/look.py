import sys
from PIL import Image
from kit import *
from folk import *
S = sys.argv[1]
def sheet(models, out, k=4, cols=18, bg=(162, 196, 178)):
    ims = [rgba(m.draw()[0]) for m in models]
    w, h = max(i.width for i in ims) + 4, max(i.height for i in ims) + 4
    s = Image.new("RGB", (w * min(cols, len(ims)), h * ((len(ims) + cols - 1) // cols)), bg)
    for n, i in enumerate(ims):
        s.paste(i, (n % cols * w + (w - i.width) // 2, n // cols * h + h - 2 - i.height), i)
    s.resize((s.width * k, s.height * k), 0).save(out)
if __name__ == "__main__":
    L = [figure(w, STAND, 0, back=b) for w in range(7) for b in (0, 1)] + [goose(0), goose(0, True), cat(0), cat(0, "sleep")]
    L += [figure(i & 1, STAND, 0, i) for i in range(18)]
    L += [figure(DOCTOR, WALK, f) for f in range(8)] + [figure(MAN, SIT, 0), figure(WOMAN, SIT, 1), figure(NURSE, WORK, 1), figure(DOCTOR, WORK, 2), figure(PORTER, SWEEP, 0), figure(PORTER, HELD, 0), figure(MAN, HAPPY, 2), figure(MAN, LIE, 0), figure(CLERK, SIT, 0), figure(WOMAN,WALK,2,5)]
    sheet(L, S + "/bed/folk.png")
    import things
    L = [f(1, True) for f in things.ALL[1:]] + [things.wilted(0, 0), things.blanket()]
    sheet(L, S + "/bed/things.png", 3, 9, (198, 210, 214))
