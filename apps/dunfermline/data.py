"""The clubs and players of 1996-97, packed (docs/DUNFERMLINE.md):
art/football/*.txt into what game.h's f_data reads. data.py OUT writes it."""
import datetime
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.join(HERE, "..", "..", "art", "football")
DIVS = ["E1", "E2", "E3", "E4", "E5", "S1", "S2", "S3", "S4"]
SPAN = {"E1": (85, 71), "E2": (71, 60.5), "E3": (60, 52), "E4": (52, 44), "E5": (45, 37), "S1": (82, 60), "S2": (59, 47), "S3": (48, 41), "S4": (43, 35)}
S1 = [82, 81, 69, 68, 65, 67.5, 64.5, 64.5, 65, 61]
COLOURS = "RBLNWKYAGMOPD"
PATTERNS = "PSHVQB"
BITS = {"GK": 1, "DR": 2, "DL": 4, "DC": 8, "MR": 16, "ML": 32, "MC": 64, "FC": 128}
# made-up players' names: common ones, put together at random
FIRST = {
    "England": "Adam Alan Andrew Anthony Ashley Barry Ben Carl Chris Craig Daniel Darren David Dean Gareth Gary Graham Ian Jamie Jason John Jonathan Karl Kevin Lee Mark Martin Matthew Michael Neil Nicky Paul Peter Philip Richard Robert Ryan Scott Shaun Simon Stephen Steve Stuart Terry Tony Wayne",
    "Scotland": "Alan Alex Alistair Allan Andrew Angus Barry Billy Brian Callum Colin Craig David Derek Donald Douglas Duncan Euan Ewan Fraser Gary Gordon Grant Greig Hamish Iain James Jim John Kenny Kevin Lee Mark Martin Neil Paul Robert Ross Scott Stephen Steven Stewart Stuart Tom Willie",
    "Wales": "Aled Andrew Carl Craig Dai Darren David Gareth Gavin Geraint Huw Ian Ieuan Jason Lee Mark Neil Owen Paul Rhys Robert Simon Steve Wayne",
    "Ireland": "Aidan Alan Barry Brendan Brian Colin Conor Damien Declan Dermot Derek Eamon Gary Gerard John Keith Kevin Liam Mark Niall Noel Owen Padraig Patrick Paul Sean Shane Stephen Terry Tony"}
LAST = {
    "England": "Abbott Ainsworth Allen Archer Atkinson Bailey Baker Barker Barnett Bates Beaumont Bell Bennett Birch Booth Bradley Brooks Burgess Burton Butler Carter Chapman Clarke Clayton Coates Cole Collins Cooke Cooper Cox Crossley Curtis Dawson Dean Dixon Dobson Downes Ellis Farrow Fenwick Fisher Fletcher Ford Foster Fowler Freeman Garner Gibbs Gilbert Goodwin Grainger Green Griffin Hadley Hall Hammond Harper Harris Hartley Hayes Hewitt Hobson Holmes Hopkins Horton Howarth Hudson Hunter Ingham Jackson Jennings Kay Kemp Kirby Knight Lawson Leach Lister Lowe Marsden Marsh Mason Matthews Mills Moore Naylor Newton Norris Oldfield Osborne Parker Payne Pearson Perkins Pickering Porter Preston Randall Reeves Richards Roberts Rowe Saunders Sharpe Shaw Simmonds Slater Spencer Stone Sutton Tanner Taylor Thorpe Turner Tyler Underwood Vickers Walker Walton Ward Watkins Webster Wells Wheeler Whitehead Wilkinson Wood Wright Yates",
    "Scotland": "Adamson Aitchison Allardyce Anderson Baird Balfour Beattie Bell Black Blair Boyle Brodie Brown Bruce Buchanan Cairns Cameron Campbell Carmichael Christie Clark Cochrane Craig Crawford Cunningham Currie Davidson Dewar Dickson Docherty Donaldson Douglas Drummond Dunbar Duncan Elder Farquhar Ferrie Findlay Fleming Forbes Forrest Fraser Galbraith Gibson Gillies Gilmour Gordon Graham Grieve Haddow Halliday Hamilton Harvie Henderson Hogg Hutchison Imrie Innes Irvine Jamieson Johnstone Keir Kennedy Kerr Kirkwood Laing Laird Lamont Lawrie Lennox Lindsay Logan Lyle MacDonald MacKay MacKenzie MacLeod Marshall Mathieson McAlpine McArthur McCabe McColl McCulloch McDougall McEwan McFarlane McGregor McIntosh McKay McLaren McLean McMillan McNab McNeil McPhee McQueen Meldrum Menzies Millar Mitchell Moffat Moir Morrison Muir Munro Murdoch Murray Nairn Napier Nicol Ogilvie Orr Paterson Petrie Pollock Rae Rankine Reid Rennie Ritchie Robertson Ross Rutherford Sharp Sinclair Smart Smith Sneddon Speirs Steele Stevenson Stewart Strachan Sutherland Tait Telfer Thomson Traynor Urquhart Waddell Walker Wallace Wardlaw Watt Weir Whyte Wilkie Wilson Wylie Young",
    "Wales": "Beynon Bowen Davies Edwards Evans Griffiths Harries Howells Hughes James Jenkins John Jones Lewis Llewellyn Lloyd Meredith Morgan Morris Owen Parry Pritchard Probert Pugh Rees Richards Roberts Rowlands Thomas Vaughan Watkins Williams",
    "Ireland": "Brady Brennan Burke Byrne Carroll Casey Connolly Daly Delaney Doherty Donnelly Doyle Duffy Dunne Farrell Finnegan Fitzpatrick Flynn Gallagher Hogan Keane Kearney Kelly Kinsella Lynch Maguire McCarthy McGrath McKenna Moran Murphy Nolan O'Brien O'Connor O'Neill O'Reilly Quinn Ryan Sheridan Walsh Whelan"}


def lines(name):
    with open(os.path.join(ART, name), encoding="ascii" if name != "europe.txt" else "utf-8") as f:
        return [x.rstrip("\n").split("|") for x in f if x.strip() and x[0] != "#"]


def blob():
    pool, at = bytearray(b"\0"), {"": 0}

    def s(t):
        if t not in at:
            at[t] = len(pool)
            pool.extend(t.encode("ascii") + b"\0")
        return at[t].to_bytes(2, "little")
    clubs, out, short = lines("clubs.txt"), bytearray(), []
    place = {}

    def more(f):                        # socks (0: like the shirt, else a colour + 1), and the change strip: whether, pattern, two colours, shorts, socks
        out = bytes([COLOURS.index(f[0]) + 1 if f and f[0] else 0])
        if len(f) < 2 or not f[1]:
            return out + bytes(6)
        p, a, b, sh, so = f[1].split()
        return out + bytes([1, PATTERNS.index(p), COLOURS.index(a), COLOURS.index(b), COLOURS.index(sh), COLOURS.index(so) + 1])
    for c in clubs:
        d, i = c[0], place.setdefault(c[0], 0)
        place[d] += 1
        n = sum(x[0] == d for x in clubs)
        a, b = SPAN[d]
        st = S1[i] if d == "S1" else a + (b - a) * i / (n - 1)
        p, k1, k2 = c[6].split()
        short.append(c[2])
        out += s(c[1]) + s(c[2]) + s(c[3]) + s(c[4]) + s("" if c[8] == "-" else c[8]) + s("Scotland" if d[0] == "S" else "England") + (int(c[5]) // 100).to_bytes(2, "little")
        out += bytes([DIVS.index(d), round(st), PATTERNS.index(p), COLOURS.index(k1), COLOURS.index(k2), COLOURS.index(c[7])]) + more(c[9:])
    for e in lines("europe.txt"):
        p, k1, k2 = e[4].split()
        short.append(e[1])
        out += s(e[0]) + s(e[1]) + s(e[2]) + s(e[0]) + s("") + s(e[2]) + (max(int(e[3]) * 9 - 420, 90)).to_bytes(2, "little")
        out += bytes([9, int(e[3]), PATTERNS.index(p), COLOURS.index(k1), COLOURS.index(k2), COLOURS.index(e[5])]) + more([])
    men, lands = lines("players.txt"), ["England", "Scotland", "Wales", "Ireland"]
    players = bytearray()
    for m in men:
        if m[4] not in lands:
            lands.append(m[4])
        y, mo, d = map(int, m[3].split("-"))
        born = (datetime.date(y, mo, d) - datetime.date(1940, 1, 1)).days
        pos = sum(BITS[x] for x in m[5].split())
        players += bytes([short.index(m[0]), lands.index(m[4])]) + s(m[1]) + s(m[2]) + born.to_bytes(2, "little")
        players += bytes([pos, int(m[6]), int(m[7]), min(int(m[8]), 120) if m[8] != "-1" else 255, int(m[9]), 0])
    names = bytearray()
    for table in (FIRST, LAST):
        for k in lands[:4]:
            w = table[k].split()
            names += len(w).to_bytes(2, "little") + b"".join(s(x) for x in w)
    land = b"".join(s(x) for x in lands)
    head = b"DfM2" + b"".join(x.to_bytes(2, "little") for x in (len(short), len(men), len(lands), len(names)))
    assert len(pool) < 65536 and len(lands) < 256
    return bytes(head + out + players + land + names + pool)


if __name__ == "__main__":
    with open(sys.argv[1], "wb") as f:
        f.write(blob())
