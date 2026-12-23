#!/usr/bin/env python3
"""The .torrent file of the pretend people in swarm.h: swarm.py OUT.torrent"""
import array, hashlib, multiprocessing, sys
SIZE, PIECE = 299700000, 262144
def data(at, n):
    a = array.array("I", (((x := (i * 2654435761) & 0xffffffff) ^ x >> 15) for i in range(at // 4, (at + n + 3) // 4)))
    return a.tobytes()[:n]
def enc(v):
    if isinstance(v, int): return b"i%de" % v
    if isinstance(v, str): v = v.encode()
    if isinstance(v, bytes): return b"%d:%s" % (len(v), v)
    if isinstance(v, list): return b"l" + b"".join(map(enc, v)) + b"e"
    return b"d" + b"".join(enc(k) + enc(v[k]) for k in sorted(v)) + b"e"
def one(i): return hashlib.sha1(data(i * PIECE, min(PIECE, SIZE - i * PIECE))).digest()
if __name__ == "__main__":
    with multiprocessing.Pool(4) as pool:
        pieces = b"".join(pool.map(one, range(-(-SIZE // PIECE)), 32))
    files = [("Reel 1 - The Ferry.mp4", 104857600), ("Reel 2 - Low Tide.mp4", 78643200), ("Reel 3 - The Lamp Room.mp4", 98566144), ("Programme notes.pdf", 1048576), ("Read me first.txt", 2048)]
    files.append(("Stills/Café window.jpg", SIZE - sum(n for _, n in files)))
    info = {"name": "Harbour Film Club", "piece length": PIECE, "pieces": pieces, "files": [{"length": n, "path": p.split("/")} for p, n in files]}
    open(sys.argv[1], "wb").write(enc({"announce": "http://tracker.example.org/announce", "info": info}))
