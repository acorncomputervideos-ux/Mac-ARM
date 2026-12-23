#!/usr/bin/env python3
"""Ledger's formulas against Python's decimal module: random sheets worked
out both ways, then again after rows and columns came in, when nothing but
places may have changed. test_ledger.py path/to/test_ledger"""
import random
import subprocess
import sys
from decimal import ROUND_HALF_UP, Decimal as D, localcontext

p = subprocess.Popen([sys.argv[1], "serve"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="latin-1")
MAXN = D(2 ** 63 - 1) / 10 ** 6
rnd = random.Random(94)


class Bad(Exception):
    pass


def fix(v):
    with localcontext() as c:
        c.prec = 60
        v = v.quantize(D("0.000001"), rounding=ROUND_HALF_UP)
    if abs(v) > MAXN:
        raise Bad("#NUM!")
    return v


def tell(s):
    p.stdin.write(s + "\n")


def ask(s):
    tell(s)
    p.stdin.flush()
    return p.stdout.readline().rstrip("\n")


def name(c, r):
    return "%s%d" % (chr(65 + c), r + 1)


def show(v):
    s = format(v, "f")
    s = s.rstrip("0").rstrip(".") if "." in s else s
    return "0" if s in ("-0", "") else s


def make(depth, r):                     # (text, how to work it out)
    k = rnd.random()
    if depth == 0 or k < .15:
        if r and rnd.random() < .6:     # a cell above
            c, q = rnd.randrange(6), rnd.randrange(r)
            ref = rnd.choice(["%s", "%s", "$%s"]) % name(c, q)
            return ref, lambda V: V(c, q)
        t = rnd.choice(["%d" % rnd.randrange(1000), "%d.%0*d" % (rnd.randrange(100), rnd.randrange(1, 7), rnd.randrange(10)), "0"])
        return t, lambda V: D(t)
    if k < .7:
        op = rnd.choice("+-*/")
        (a, fa), (b, fb) = make(depth - 1, r), make(depth - 1, r)

        def f(V):
            # as the sheet does it: left, then right, and the left's trouble first
            left = right = None
            try:
                left = fa(V)
            except Bad as e:
                left = e
            try:
                right = fb(V)
            except Bad as e:
                right = e
            for x in (left, right):
                if isinstance(x, Bad):
                    raise x
            with localcontext() as c:
                c.prec = 60
                if op == "/" and right == 0:
                    raise Bad("#DIV/0!")
                return fix(left + right if op == "+" else left - right if op == "-" else left * right if op == "*" else left / right)
        return "(%s %s %s)" % (a, op, b), f
    if k < .85 and r > 1:
        c0, c1 = sorted(rnd.randrange(6) for _ in "ab")
        r0, r1 = sorted(rnd.randrange(r) for _ in "ab")
        fn = rnd.choice(["SUM", "MIN", "MAX", "COUNT", "AVERAGE"])

        def g(V):
            vs, bad = [], None
            for q in range(r0, r1 + 1):
                for c in range(c0, c1 + 1):
                    try:
                        vs.append(V(c, q))
                    except Bad as e:
                        bad = bad or e
            if fn == "COUNT":
                return D(len(vs))
            total = sum(vs, D(0))
            if bad:
                raise bad
            if fn in ("SUM", "AVERAGE"):
                fix(total)
            return fix({"SUM": lambda: total, "MIN": lambda: min(vs), "MAX": lambda: max(vs), "AVERAGE": lambda: total / len(vs)}[fn]())
        return "%s(%s:%s)" % (fn, name(c0, r0), name(c1, r1)), g
    (a, fa), (b, fb), (c, fc) = make(depth - 1, r), make(depth - 1, r), make(depth - 1, r)
    return "IF(%s>1, %s, %s)" % (a, b, c), lambda V: fb(V) if fa(V) > 1 else fc(V)


checks = bad = 0
for sheet in range(120):
    tell("c")
    want, texts = {}, {}
    ROWS = 14
    for r in range(ROWS):
        for c in range(6):
            while True:
                t, f = make(rnd.randrange(4), r)
                if len(t) < 105:
                    break
            texts[c, r] = t

            def V(c, r):
                v = want[c, r]
                if isinstance(v, Bad):
                    raise v
                return v
            try:
                want[c, r] = fix(f(V))
            except Bad as e:
                want[c, r] = e
    order = list(texts)
    rnd.shuffle(order)
    for c, r in order:
        tell("p %s =%s" % (name(c, r), texts[c, r]))
    tell("r")
    at = {k: k for k in texts}
    for stage in range(3):
        for k, v in want.items():
            got = ask("g " + name(*at[k]))
            w = str(v) if isinstance(v, Bad) else show(v)
            checks += 1
            if got != w:
                bad += 1
                if bad < 12:
                    print("FAIL sheet %d stage %d %s: =%s gave %s, not %s (now %s)" % (sheet, stage, name(*k), texts[k], got, w, ask("t " + name(*at[k]))))
        cols, where, n = stage == 1, rnd.randrange(6), rnd.randrange(1, 4)
        assert ask("%s %d %d" % ("j" if cols else "i", where, n)) == "ok"
        tell("r")
        at = {k: ((c + n if cols and c >= where else c), (r + n if not cols and r >= where else r)) for k, (c, r) in at.items()}
p.stdin.close()
print("ledger against decimal: %d checks, %d failed" % (checks, bad))
sys.exit(bad != 0)
