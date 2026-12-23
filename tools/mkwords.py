#!/usr/bin/env python3
"""The spelling checker's words (original code; docs/SPELLING.md):

    mkwords.py pack third_party/words/words.txt OUT    the card's ninefold/Dictionary
    mkwords.py make SCOWL_FOLDER words.txt             run once, by hand: words.txt from SCOWL's lists

words.txt has a word a line and, after a space, how common it is (0 most, 1;
nothing: least) and B or A when only British or American English has it.

The Dictionary: "NFWD", then little-endian 32-bit numbers: the version (1),
how many links there are, and the links. A link is a letter (Mac Roman, bits
0-7), whether it is its place's last one (bit 8), and the place it leads to:
the number of that place's first link (bits 9-31). Link 0 begins the first
place. A "letter" from 1 to 9 ends a word: 1 + 3 x how common + (0 both, 1
British, 2 American). Places that lead to the same endings are one.
"""
import os
import re
import struct
import sys
import unicodedata


def pack(words):
    """[(bytes, code)] sorted, to the links: a minimal automaton, built word by word."""
    seen, final = {}, []            # a place's content -> its number; the places
    stack = [[]]                    # the last word's way: each [(letter, place)]
    last = b""

    def close(depth):
        while len(stack) > depth:
            node = tuple(stack.pop())
            if node not in seen:
                seen[node] = len(final)
                final.append(node)
            c, _ = stack[-1][-1]
            stack[-1][-1] = (c, seen[node])
    for w in words:
        k = 0
        while k < min(len(w), len(last)) and w[k] == last[k]:
            k += 1
        close(k + 1)
        for c in w[k:]:
            stack[-1].append((c, -1))
            stack.append([])
        last = w
        # the final "letter" leads nowhere
        stack.pop()
        stack[-1][-1] = (w[-1], None)
    close(1)
    final.append(tuple(stack[0]))
    at, n = {}, 0
    for i in reversed(range(len(final))):       # the first place first
        at[i] = n
        n += len(final[i])
    out = []
    for i in reversed(range(len(final))):
        for j, (c, to) in enumerate(final[i]):
            out.append(c | (j == len(final[i]) - 1) << 8 | (0 if to is None else at[to]) << 9)
    return out


def do_pack(src, out):
    words = []
    for line in [t for f in (src, os.path.join(os.path.dirname(src), "more.txt")) for t in open(f, encoding="utf-8")]:
        if line.startswith("#") or not line.strip():
            continue
        w, _, tag = line.rstrip("\n").partition(" ")
        rank = 0 if "0" in tag else 1 if "1" in tag else 2
        words.append(w.encode("mac_roman") + bytes([1 + rank * 3 + (1 if "B" in tag else 2 if "A" in tag else 0)]))
    best = {}                           # a word in both files: as the second has it
    for w in words:
        best[w[:-1]] = w
    links = pack(sorted(best.values()))
    with open(out, "wb") as f:
        f.write(b"NFWD" + struct.pack("<II", 1, len(links)) + struct.pack("<%dI" % len(links), *links))
    print("%s: %d words, %d KB" % (out, len(words), (12 + 4 * len(links)) // 1024))


def do_make(folder, out):
    common, where = {}, {}
    for name in os.listdir(folder):
        m = re.match(r"(english|british|british_z|american)-(words|upper|contractions|proper-names|abbreviations)\.(\d+)$", name)
        if not m or int(m.group(3)) > 60:
            continue
        for w in open(os.path.join(folder, name), encoding="utf-8").read().split():
            level = int(m.group(3))
            plain = unicodedata.normalize("NFD", w).encode("ascii", "ignore").decode()
            if plain != w and plain and w[0].islower():
                common[plain] = min(common.get(plain, 99), 2)   # "cafe" will do for "café"
                where[plain] = where.get(plain, "") + "BA"
            common[w] = min(common.get(w, 99), 0 if level <= 20 else 1 if level <= 40 else 2)
            where[w] = where.get(w, "") + ("B" if m.group(1).startswith("british") else "A" if m.group(1) == "american" else "BA")
    lines = []
    for w in sorted(common):
        try:
            w.encode("mac_roman")
        except UnicodeEncodeError:
            continue
        if w.endswith("'s") and w[:-2] in common and w not in ("it's", "that's", "he's", "she's", "let's", "what's", "who's", "there's", "here's", "where's", "how's"):
            continue                    # the checker sees to those
        if len(w) == 1 or w.endswith("."):
            continue
        both = "B" in where[w] and "A" in where[w]
        tag = ("01"[common[w]] if common[w] < 2 else "") + ("" if both else where[w][0])
        lines.append(w + (" " + tag if tag else ""))
    with open(out, "w", encoding="utf-8") as f:
        f.write("# From SCOWL 2020.12.07 (COPYRIGHT.txt) by tools/mkwords.py\n" + "\n".join(lines) + "\n")
    print(len(lines))


if __name__ == "__main__":
    if len(sys.argv) != 4 or sys.argv[1] not in ("pack", "make"):
        sys.exit(__doc__)
    (do_pack if sys.argv[1] == "pack" else do_make)(*sys.argv[2:])
