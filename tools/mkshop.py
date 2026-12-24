#!/usr/bin/env python3
"""Fill the shelf of Corner Shop: the project ninefold-shop, beside this one (docs/SHOP.md). Original.

    tools/mkshop.py [--put NAME.nfapp]... [--system Ninefold-Update.zip] [--date "24 December 2026"]

What there is to say of each thing is in its shelf.toml; its version and
what is new come from the package itself. --put puts a new package on the
shelf in the old one's place. The list (catalogue.txt) is then written
again, with a higher number if anything in it has changed: that is all a
Pi needs to see the update.
"""
import argparse
import datetime
import hashlib
import io
import os
import re
import sys
import tomllib
import zipfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
import icons  # noqa: E402
from PIL import Image  # noqa: E402



def slug(name):
    return re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-")


def listed(data, what):
    """The list inside a package or an update: {name, version, needs, by, notes, opens}."""
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        text = z.read(what).decode("utf-8").split("\n")
        out = {"notes": [l[2:] for l in text if l.startswith("* ")]}
        for l in text:
            k, _, v = l.partition(" ")
            if k in ("name", "version", "needs", "by") and k not in out:
                out[k] = v
            elif k == "file":
                sha, size, path = v.split(" ", 2)
                out.setdefault("opens", path)
                if hashlib.sha256(z.read(path)).hexdigest() != sha:
                    sys.exit("mkshop: %s is damaged" % path)
    return out


def sheet(names):
    """The icons, 64 x 64, one below the other."""
    im = Image.new("RGBA", (64, 64 * len(names)))
    for i, n in enumerate(names):
        a = getattr(icons, n)()
        m, px = icons.M, []
        for k in range(m * m):
            q = a.a[k]
            px.append(tuple(min(255, int(v / q * 255 + .5)) for v in (a.r[k], a.g[k], a.b[k])) + (int(q * 255 + .5),) if q > 0 else (0, 0, 0, 0))
        big = Image.new("RGBA", (m, m))
        big.putdata(px)
        im.paste(big.convert("RGBa").resize((64, 64), Image.BOX).convert("RGBA"), (0, 64 * i))
    b = io.BytesIO()
    im.save(b, "PNG", optimize=True)
    return b.getvalue()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--put", action="append", default=[], metavar="FILE.nfapp")
    ap.add_argument("--system", metavar="UPDATE.zip")
    ap.add_argument("--date")
    ap.add_argument("--shop", default=os.path.join(ROOT, "..", "ninefold-shop"), help="another shelf, to try things on")
    a = ap.parse_args()
    SHOP, FILES = a.shop, os.path.join(a.shop, "files")
    if not os.path.exists(os.path.join(SHOP, "shelf.toml")):
        sys.exit("mkshop: no shelf at %s: clone ninefold-shop beside this project, or say --shop" % SHOP)
    os.makedirs(FILES, exist_ok=True)
    plan = tomllib.load(open(os.path.join(SHOP, "shelf.toml"), "rb"))
    known = {i["name"]: i for i in plan["item"]}

    def replace(old, new, data):
        for f in os.listdir(FILES):
            if re.fullmatch(old, f) and f != new:
                os.remove(os.path.join(FILES, f))
        with open(os.path.join(FILES, new), "wb") as f:
            f.write(data)

    for p in a.put:
        data = open(p, "rb").read()
        l = listed(data, "Ninefold Application.txt")
        if l["name"] not in known:
            sys.exit("mkshop: say something of %s in shelf.toml first" % l["name"])
        if not l["notes"]:
            sys.exit("mkshop: %s doesn't say what is new" % p)
        s = slug(l["name"])
        replace(re.escape(s) + r"-[0-9.]+\.nfapp", "%s-%s.nfapp" % (s, l["version"]), data)
    if a.system:
        data = open(a.system, "rb").read()
        v = listed(data, "Ninefold Update.txt")["version"]
        replace(r"ninefold-[0-9.]+-update\.zip", "ninefold-%s-update.zip" % v, data)

    out, used, art = [], set(), []
    for i in plan["item"]:
        s = slug(i["name"])
        system = i["shelf"] == "System"
        pat = r"ninefold-([0-9.]+)-update\.zip" if system else re.escape(s) + r"-([0-9.]+)\.nfapp"
        have = [f for f in os.listdir(FILES) if re.fullmatch(pat, f)]
        if len(have) != 1 and not (system and not have):
            sys.exit("mkshop: %d packages of %s in files/" % (len(have), i["name"]))
        l = {"version": i.get("version"), "needs": "1.0", "by": "Indigo Computers", "notes": i.get("notes", [])}
        lines = []
        if have:
            data = open(os.path.join(FILES, have[0]), "rb").read()
            l.update(listed(data, "Ninefold Update.txt" if system else "Ninefold Application.txt"))
            if not system and l["name"] != i["name"]:
                sys.exit("mkshop: %s holds %s" % (have[0], l["name"]))
            lines.append("file %s %d %s" % (have[0], len(data), hashlib.sha256(data).hexdigest()))
            used.add(have[0])
        head = ["item " + i["name"], "version " + l["version"], "shelf " + i["shelf"], "by " + l["by"], "needs " + l["needs"],
                "line " + i["line"], "about " + " ".join(i["about"].split()), "icon %d" % len(art)]
        art.append(i["icon"])
        if not system:
            head.append("opens " + l["opens"])
        if i.get("picture"):
            if not os.path.exists(os.path.join(FILES, i["picture"])):
                sys.exit("mkshop: no picture %s" % i["picture"])
            head.append("picture " + i["picture"])
            used.add(i["picture"])
        out += [""] + head + lines + ["* " + n for n in l["notes"][:5]]
    png = sheet(art)
    name = "icons-%s.png" % hashlib.sha256(png).hexdigest()[:8]
    replace(r"icons-[0-9a-f]+\.png", name, png)
    used.add(name)
    left = set(os.listdir(FILES)) - used
    if left:
        sys.exit("mkshop: nothing uses " + ", ".join(sorted(left)))

    body = "\n".join(["sheet " + name] + out) + "\n"
    if not body.isascii():
        sys.exit("mkshop: plain letters only, please: %r" % [c for c in body if ord(c) > 126][:5])
    cat, issue = os.path.join(SHOP, "catalogue.txt"), 0
    if os.path.exists(cat):
        old = open(cat, encoding="utf-8").read()
        issue = int(re.search(r"^issue (\d+)$", old, re.M).group(1))
        if old.split("\n", 3)[3] == body:
            print("shop: nothing has changed (list %d, %d things)" % (issue, len(art)))
            return
    d = datetime.date.today()
    date = a.date or "%d %s" % (d.day, d.strftime("%B %Y"))
    with open(cat, "w", encoding="utf-8") as f:
        f.write("Ninefold Shelf 1\nissue %d\ndate %s\n%s" % (issue + 1, date, body))
    print("shop: list %d, %d things, %d KB" % (issue + 1, len(art), sum(os.path.getsize(os.path.join(FILES, f)) for f in used) // 1024))


if __name__ == "__main__":
    main()
