#!/usr/bin/env python3
"""Sample sheets for Ledger (all original): files of the kind apps/ledger/sheet.h
reads. mksdimg.py puts them on the card; tests/host/test_ledger.c reads them
too:  tools/sheets.py DIR"""
import os
import sys

PLAIN, WHOLE, TWO, POUND, DOLLAR, EURO, PERCENT = range(7)
BOLD, LEFT, MIDDLE, RIGHT = 8, 16, 32, 48
YELLOW, GREEN, BLUE, PINK, ORANGE, PURPLE, GREY = (i << 6 for i in range(1, 8))
BARS, LINES, PIE = 1, 2, 3


class Sheet:
    def __init__(self, widths, chart=None):
        self.out = ["Ledger 1"] + ["w %s %d" % w for w in widths.items()]
        if chart:
            self.out.append("g %d %s %s" % chart)

    def row(self, r, cells, looks=(), first="A"):
        for i, t in enumerate(cells):
            look = looks if isinstance(looks, int) else looks[i] if i < len(looks) else 0
            if t != "" or look:
                self.out.append("c %s%d %03x %s" % (chr(ord(first) + i), r, look, t))

    def data(self):
        return ("\n".join(self.out) + "\n").encode("mac_roman")


def budget():
    s = Sheet({"A": 150, "B": 90, "C": 90, "D": 90, "E": 170}, (PIE, "A4", "B10"))
    s.row(1, ["A week by the sea"], BOLD)
    s.row(3, ["For four people", "Planned", "Spent", "Left", "Notes"], [BOLD | BLUE] + [BOLD | BLUE | RIGHT] * 3 + [BOLD | BLUE])
    items = [("Cottage", 420, 420, "Paid in June"), ("Train tickets", 168, 154.5, "Family railcard"), ("Food", 210, 187.35, ""),
             ("Ice cream", 30, 46.8, "It was hot"), ("Boat trip", 72, 72, "Saw two seals"), ("Museum", 28, 0, "Shut on Mondays"),
             ("Buckets and spades", 15, 11.99, "")]
    for i, (what, plan, spent, words) in enumerate(items):
        r = 4 + i
        s.row(r, [what, "%g" % plan, "%g" % spent, "=B%d-C%d" % (r, r), words], [0, POUND, POUND, POUND, 0])
    s.row(11, ["Altogether", "=SUM(B4:B10)", "=SUM(C4:C10)", "=SUM(D4:D10)", '=IF(D11<0,"Over!","Within the budget")'],
          [BOLD | YELLOW] + [BOLD | YELLOW | POUND] * 3 + [BOLD | YELLOW])
    s.row(13, ["People", "4"])
    s.row(14, ["Each", "", "=C11/B13"], [0, 0, POUND])
    s.row(15, ["Of the plan, spent", "", "=ROUND(C11/B11,3)"], [0, 0, PERCENT])
    return s.data()


def tables():
    s = Sheet({c: 44 for c in "ABCDEFGHIJKLM"})
    s.row(1, ["x"] + [str(i) for i in range(1, 13)], BOLD | GREEN | MIDDLE)
    for r in range(2, 14):
        s.row(r, [str(r - 1)] + ["=$A%d*%s$1" % (r, chr(65 + c)) for c in range(1, 13)],
              [BOLD | GREEN | MIDDLE] + [YELLOW if c == r - 1 else 0 for c in range(1, 13)])
    s.row(15, ["Every cell is one formula, copied: $ keeps the row or the column still."])
    return s.data()


def savings():
    s = Sheet({"A": 110, "B": 100, "C": 100, "D": 100}, (LINES, "A6", "D26"))
    s.row(1, ["Saving up"], BOLD)
    s.row(2, ["Put by each year", "600"], [0, POUND | PINK])
    s.row(3, ["Interest", "4%"], [0, PERCENT | PINK])
    s.row(4, ["Change the pink ones and watch the lines."])
    s.row(6, ["Year", "Put by", "With interest", "Gained"], [BOLD | BLUE | MIDDLE] + [BOLD | BLUE | RIGHT] * 3)
    for i in range(20):
        r = 7 + i
        s.row(r, [str(i + 1), "=$B$2" if not i else "=B%d+$B$2" % (r - 1),
                  "=$B$2*(1+$B$3)" if not i else "=(C%d+$B$2)*(1+$B$3)" % (r - 1), "=C%d-B%d" % (r, r)], [MIDDLE, POUND, POUND, POUND])
    return s.data()


def rainfall():
    days = "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()
    a = [82, 60, 57, 51, 44, 53, 48, 62, 66, 91, 97, 88]
    b = [61, 74, 40, 66, 58, 31, 72, 85, 49, 104, 79, 96]
    return "".join(["Month,Hill,Harbour\r\n"] + ["%s,%d,%d\r\n" % x for x in zip(days, a, b)]).encode()


def sheets():
    return {"Holiday Budget": budget(), "Times Tables": tables(), "Saving Up": savings(), "Rainfall.csv": rainfall()}


if __name__ == "__main__":
    os.makedirs(sys.argv[1], exist_ok=True)
    for name, data in sheets().items():
        with open(os.path.join(sys.argv[1], name.replace(" ", "_")), "wb") as f:
            f.write(data)
