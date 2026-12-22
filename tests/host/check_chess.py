#!/usr/bin/env python3
"""Compare games Chess's rules made (test_chess games) with python-chess:
how many legal moves there were, how each was written, how it ended.
Skipped if python-chess isn't there. Original code."""
import subprocess, sys
try:
    import chess
except ImportError:
    print("chess: python-chess not installed, comparison skipped")
    sys.exit(0)
out = subprocess.run([sys.argv[1], "games", sys.argv[2], sys.argv[3]], capture_output=True, text=True)
moves = 0
for g, line in enumerate(out.stdout.splitlines()):
    b = chess.Board()
    *ms, end = line.split()
    for m in ms:
        n, s = m.split(":")
        assert int(n) == b.legal_moves.count(), (g, b.fen(), n)
        mv = b.parse_san(s)
        assert b.san(mv) == s, (g, b.fen(), s, b.san(mv))
        b.push(mv)
        moves += 1
    want = ("checkmate" if b.is_checkmate() else "stalemate" if b.is_stalemate() else "toofew" if b.is_insufficient_material() else
            "fifty" if b.halfmove_clock >= 100 else "threefold" if b.is_repetition(3) else "going")
    assert end == want, (g, end, want, b.fen())
assert out.returncode == 0 and moves, out.stdout[-300:]
print(f"chess: {g + 1} games, {moves} moves, the same as python-chess")
