#!/usr/bin/env python3
"""art/football/players.txt out of what Wikidata says of players' careers
(CC0; docs/DUNFERMLINE.md): who was where in the season of 1996-97, and an
estimate of how good each was and would be. The estimates are this program's:
from the clubs somebody played for, how often, how old, how many goals and
caps; then each squad is moved until its best eleven are as strong as the
club's place in the real table. squads.py DIR: the answers as they came."""
import collections
import glob
import json
import os
import re
import sys
import unicodedata

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.join(HERE, "..", "art", "football")
D = sys.argv[1]
SPAN = {"E1": (85, 71), "E2": (71, 60.5), "E3": (60, 52), "E4": (52, 44), "E5": (45, 37), "S1": (82, 60), "S2": (59, 47), "S3": (48, 41), "S4": (43, 35)}
OLD_FIRM = {"Rangers": 82, "Celtic": 81, "Dundee United": 69, "Heart of Midlothian": 68, "Dunfermline Athletic": 65, "Aberdeen": 67.5, "Kilmarnock": 64.5,
            "Motherwell": 64.5, "Hibernian": 65, "Raith Rovers": 61}
LEFT = """Stuart Pearce|Julian Dicks|Denis Irwin|Ryan Giggs|Graeme Le Saux|Steve Guppy|Alan Wright|Nigel Winterburn|Stig Inge Bjornebye|Tony Dorigo|Andy Hinchcliffe|David Unsworth
Lee Sharpe|Phil Neville|Jason Wilcox|John Beresford|Robbie Elliott|David Ginola|Mark Kennedy|Scott Minto|Chris Powell|Ian Harte|Gary Speed|Paul Merson|Steve Froggatt|Simon Charlton
Francis Benali|David Burrows|Andy Sinton|Ian Nolan|Alan Kimble|Marcus Gayle|Mike Whitlow|Justin Edinburgh|Clive Wilson|David Robertson|Joachim Bjorklund|Brian Laudrup|Jorg Albertz|Tosh McKinlay
Maurice Malpas|Andy McLaren|Neil McCann|Colin Cameron|Derek Fleming|Colin Miller|Stewart Petrie|Stephen Glass|Rob McKinnon|Tom Boyd|Allan Moore|Dave Bowman|Martin Taylor|Gary Naysmith
Andrea Silenzi|Paolo Maldini|Roberto Carlos|Bixente Lizarazu|Jordi Cruyff|Patrik Berger|John Barnes|Paul Furlong|Jason Dozzell|Nathan Blake|Tony Daley|Mark Venus|Steve Harkness|Gary Rowett
Ulf Kirsten|Christian Ziege|Jorg Heinrich|Edgar Davids|Winston Bogarde|Pavel Nedved|Marc Overmars|Peter Hoekstra|Alessandro Orlando|Darren Eadie|Mark Bowen|Rob Newman|Graham Potter"""
LEFT = set(LEFT.replace("\n", "|").split("|"))
CENTRE = set("Marcel Desailly|Franco Baresi|Philippe Albert|Alan Hansen".split("|"))
PART = {"van", "de", "di", "den", "der", "la", "el", "von", "dos", "da", "do", "du", "le", "del", "st", "st.", "ter", "mac", "ten", "dello", "della", "al", "ben", "vande", "vanden"}


def ascii_(s):
    for a, b in (("ø", "o"), ("Ø", "O"), ("ł", "l"), ("Ł", "L"), ("ß", "ss"), ("æ", "ae"), ("Æ", "Ae"), ("đ", "d"), ("Đ", "D"), ("ı", "i"), ("’", "'"), ("‘", "'"), ("þ", "th"), ("ð", "d"), ("–", "-"), ("œ", "oe")):
        s = s.replace(a, b)
    return unicodedata.normalize("NFKD", s).encode("ascii", "ignore").decode()


def split(name):
    w = [x for x in ascii_(re.sub(r"\s*\(.*\)", "", name)).split() if x not in ("Jr.", "Jr", "Sr.", "Junior,")]
    if len(w) == 1:
        return "", w[0]
    k = len(w) - 1
    while k > 1 and w[k - 1].lower() in PART:
        k -= 1
    if len(w) == 2:
        k = 1
    last = " ".join(w[k:])
    return w[0], last.split("-")[-1] if len(last) > 14 and "-" in last else {"van Bronckhorst": "v. Bronckhorst"}.get(last, last)


def lines(f):
    return [x.rstrip("\n").split("|") for x in open(os.path.join(ART, f), encoding="utf-8") if x.strip() and x[0] != "#"]


def load(f):
    return json.load(open(os.path.join(D, f)))


v = lambda x, k: x[k]["value"].rsplit("/entity/", 1)[-1] if k in x else None  # noqa: E731
clubs, europe = lines("clubs.txt"), lines("europe.txt")
strength, short, land, q_of = {}, {}, {}, {}
wiki = load("clubs.json")
full = {"Rangers": "Rangers"}
for d in SPAN:
    here = [c for c in clubs if c[0] == d]
    for i, c in enumerate(here):
        a, b = SPAN[d]
        s = OLD_FIRM.get(c[1]) or a + (b - a) * i / (len(here) - 1)
        if d[0] == "E" and d < "E5" or d[0] == "S":
            q = next((w[3] for w in wiki if w[1] == c[1] or (w[1] == "Chester" and c[1] == "Chester City")), None)
        else:
            q = None
        c.append(q)
        if q:
            strength[q], short[q], land[q] = s, c[2], "Scotland" if d[0] == "S" else "England"
        c.append(s)
extra = load("extra.json")
conf = [c for c in clubs if c[0] == "E5"]
for (d, t, u, q), c in zip([e for e in extra if e[0] == "C"], conf):
    c[9] = q
    if q:
        strength[q], short[q], land[q] = c[10], c[2], "England"
for (d, t, u, q), e in zip([e for e in extra if e[0] == "X"], europe):
    assert t == e[6], (t, e)
    if q:
        strength[q], short[q], land[q] = float(e[3]), e[1], e[2]
missing = [c[1] for c in clubs if not c[9]] + [e[0] for e in europe if e[1] not in short.values()]
if missing:
    print("no entry:", missing)
dead = dict.fromkeys(load("women.json"), 1)          # the women's sides are filed under the same clubs
dead.update(load("dead.json"))

P = {}
for f in glob.glob(os.path.join(D, "pp", "a*")):
    for x in json.load(open(f)):
        p = P.setdefault(v(x, "p"), dict(n=v(x, "n") or v(x, "w"), b=None, pr=0, pos=set(), nat=set(), sp=set(), bp=set(), car=[], teams={}))
        b, pr = v(x, "b"), int(v(x, "pr") or 0)
        if b and pr > p["pr"]:
            p["b"], p["pr"] = b[:10], pr
        for a, k in (("pos", "pos"), ("nat", "nat"), ("sp", "sp"), ("bpc", "bp")):
            p[k] |= set(filter(None, (v(x, a) or "").split("|")))
for f in glob.glob(os.path.join(D, "pp", "b*")):
    for x in json.load(open(f)):
        s, e = v(x, "s"), v(x, "e")
        num = lambda k: int(float(v(x, k))) if k in x and re.match(r"^\+?\d+(\.\d+)?$", v(x, k)) else None  # noqa: E731
        P[v(x, "p")]["car"].append([v(x, "t"), v(x, "tn") or "?", int(s[:4]) if s and s[:4].isdigit() else None, int(e[:4]) if e and e[:4].isdigit() else None, num("a"), num("g"), v(x, "l")])

squad = collections.defaultdict(list)
for q, p in P.items():
    if not p["n"] or not p["b"] or q in dead or not p["pos"] - {"goalkeeper coach"}:
        continue
    caps = [c for c in p["car"] if re.search(r"national", c[1]) and not re.search(r"under|women|\bB\b|youth|amateur|Olympic|schoolboy|semi", c[1], re.I)]
    p["caps"] = min(max([c[4] or 0 for c in caps] or [0]), 100)
    p["land"] = re.sub(r"( men's)? national.*", "", max(caps, key=lambda c: c[4] or 0)[1]) if caps else None
    car = {}
    for c in p["car"]:
        if c[2] and not re.search(r"national|under-|Olympic|youth|academy|reserves|\bB\b|\bII\b", c[1], re.I):
            k = (c[0], c[2], c[3])
            if k not in car or (c[4] or 0) > (car[k][4] or 0):
                car[k] = c
    car = sorted(car.values(), key=lambda c: (c[2], c[3] or 9999))
    end = lambda c: c[3] or (c[2] + 3 if c is not car[-1] else 9999)  # noqa: E731
    age = 1996 - int(p["b"][:4]) + (0 if p["b"][5:] <= "08-10" else -1)
    p["age"] = age
    if not 15 <= age <= 43:
        continue

    def loan(c):
        return (c[6] and "loan" in c[6]) or any(o is not c and o[2] <= c[2] and end(o) >= end(c) and end(o) - o[2] > end(c) - c[2] for o in car)
    now = [c for c in car if c[2] <= 1996 < end(c) and not loan(c)]
    came = [c for c in now if c[2] == 1996]
    if not now:
        continue
    c = (came or now)[-1]
    if c[0] not in strength or (c[3] is None and c[4] is None and c[2] < 1994) or (c[3] is None and age > 34 and c[2] < 1992):
        continue
    if (c[4] is None or c[4] == 0) and (age > 23 or c[3] is None) and not (("goalkeeper" in p["pos"]) and c[3]):
        continue                        # on the books and nothing more is known
    home = strength[c[0]]
    best = sorted(((strength.get(x[0], 58 if x[4] else 40), x[4] or 0, x) for x in car), key=lambda t: -t[0])

    def quality(pick):                  # the clubs of his best hundred and fifty games
        left, tot = 150, 0.0
        for s, n, x in best:
            if pick(x) and left:
                k = min(left, n)
                tot, left = tot + s * k, left - k
        return (tot + 36 * left) / 150
    peak = quality(lambda x: True) + min(p["caps"], 60) / 11
    then = quality(lambda x: x[2] < 1997) + (min(p["caps"], 60) / 14 if age > 25 else 0)
    years = max(min(end(c), c[2] + 12) - c[2], 1)
    share = min((c[4] or 0) / years / 34.0, 1.05)
    r = home + (share - 0.6) * 15 + (peak - home) * 0.22 + min(p["caps"], 60) / 16
    if age < 23:
        r -= (23 - age) * 2.3 * (1.35 - share)
    if age < 21:
        r -= (21 - age) * 4
    if age > 32:
        r -= (age - 32) * 0.9 * (0.5 if "goalkeeper" in p["pos"] else 1)
    if "goalkeeper" in p["pos"]:
        r = home - 9 + share * 13 + (peak - home) * 0.18 + p["caps"] / 20
    p["r"], p["peak"], p["club"] = r, peak, c[0]
    games = sum(x[4] or 0 for x in car)
    p["rate"] = 100 * sum(x[5] or 0 for x in car) / games if games > 25 else -1
    squad[c[0]].append(q)


# Where they really played, where Wikidata only says "defender" or "midfielder" (from memory of the time)
WHERE = {}
for _line in """DC|Gary Pallister,Alan Stubbs,Steve Walsh,Phil Babb,Tony Adams,Neil Ruddock,Richard Gough,Craig Moore,Gordan Petric,David Weir,Stuart McCall x,Gary Mabbutt,John Scales,Chris Coleman,Christian Dailly,Dave Watson,Julian Watts,Alan Reeves,Rio Ferdinand,Steve Potts,David May,Colin Hill,Dave McPherson,Shaun Dennis,Steven Pressley,Henning Berg,Neil Cox x,Derek Whyte,Curtis Fleming x,Andy Melville,Gerard Wiekens,Neale Fenn x,Rob Jones x,Brian Martin,Gordon Hunter,Jamie Carragher,Simon Grayson x,Lucas Radebe,Francis Benali x
DR|Rob Jones,Simon Grayson,Dan Petrescu,Steve Clarke,Neil Cox,Curtis Fleming,Barry Venison,Alex Cleland,Jackie McNamara,Kevin Cunningham,Kenny Cunningham,Stewart McKimmie,Earl Barrett,Jason Dodd,Gary Kelly,Gary Neville,Des Lyttle,Brian Borrows,Tim Breacker,Jeff Kenna,Dariusz Kubicki,Stephen Carr,Jason McAteer x,Pontus Kamark,Gary Charles,Gary Locke,Willie Miller,Angus MacPherson,Marc Hottiger
DL|Steve Staunton,Ben Thatcher,Martin Scott,Michael Gray x,Stuart Pearce,Neil Pointon,Tony Dorigo,Jimmy McQuilken,Alan Kimble,Colin Miller,Dylan Kerr,Rob McKinnon x
DC DL|Phil Neville
DR DL|Fernando Nelson,Andy Dow
DR MR|Jason McAteer,Philippe Clement
MR|Chris Waddle,David Beckham,Robert Lee x,Keith Gillespie,Andrei Kanchelskis,Darren Anderton,Karel Poborsky,Steve McManaman,Stuart Ripley,Steve Stone,Trevor Steven,Kevin McAllister,Neal Ardley,Ray Parlour,Joe Miller,Tony Rougier,Allan Moore,Graham Stuart,Bryan Roy x,Regi Blinker x
MC|Nicky Butt,Rob Lee,Robert Lee,David Platt,Paul Scholes,Ian Taylor,Eddie Newton,David Howells,Allan Nielsen,Carlton Palmer,Darryl Powell,Robbie Mustoe,Bryan Robson,Craig Hignett,John Ebbrell,Jim Magilton,Paul Bracewell,Mark Pembridge,Stuart McCall,Paul McStay,Brian O'Neil,Morten Wieghorst,Lars Zetterlund,Charlie Miller,Colin Cameron,Mark Reilly,Billy Davies,Pat McGinlay,Craig Robertson,Brian Rice,Simon Valakari,Zinedine Zidane,Fernando Hierro x,Demetrio Albertini,Paul Gascoigne,Gary Speed,Clarence Seedorf,Dietmar Hamann,David Hopkin,Roy Keane,Lars Bohinen,Steve Oakes,Robbie Fowler x,Ian Durrant,Lee Bowyer,John Moncur,Frank Lampard,Andy Mitchell,Gareth Farrelly
MC FC|Jurgen Klopp,Matt Le Tissier,Darren Jackson,Gareth Whittingham x,Gianfranco Zola x,Paul Simpson x
ML|Michael Gray,Steve Froggatt,Oyvind Leonhardsen,Regi Blinker,Bryan Roy,Paul Simpson,Allan Johnston,Stan Lazaridis,Ruel Fox,John Salako,Peter Beagrie,Stewart Petrie x,Craig Hignett x,Neil McCann,Stephen Glass
MR FC|Hamish French,Darren Huckerby x
FC|Ole Solskjaer,Ole Gunnar Solskjaer,Ronny Rosenthal,Florin Raducioiu,Dion Dublin x,Darren Huckerby,Paolo Di Canio,Brian Laudrup x,Gianfranco Zola,Peter Ndlovu,Alessandro Del Piero,Harry Kewell x
DC FC|Dion Dublin,Paul Warhurst,Ian Marshall
FC ML|Brian Laudrup,Tony Yeboah x,Marcus Gayle,Harry Kewell
MC DC|Ruud Gullit,Marcel Desailly,Matthias Sammer,Kevin Ball
FC MC|Brian McClair,Peter Beardsley,Eric Cantona,Dennis Bergkamp,Faustino Asprilla,Teddy Sheringham""".split("\n"):
    for _n in _line.split("|")[1].split(","):
        if not _n.endswith(" x"):
            WHERE[_n] = _line.split("|")[0]
# and how good they were that very summer, where a whole career says it badly
SUMMER = {"Alan Shearer": 94, "Eric Cantona": 91, "Peter Schmeichel": 91, "Dennis Bergkamp": 88, "Robbie Fowler": 88, "Ryan Giggs": 88, "Paul Gascoigne": 86, "Brian Laudrup": 88, "David Seaman": 89,
          "Steve McManaman": 87, "Roy Keane": 88, "Stuart Pearce": 85, "Matt Le Tissier": 85, "Gianfranco Zola": 88, "Juninho Paulista": 86, "Fabrizio Ravanelli": 87, "Michael Owen": 63, "Jamie Carragher": 60,
          "Rio Ferdinand": 66, "Frank Lampard": 62, "David Beckham": 80, "Phil Neville": 77, "Gary Neville": 82, "Paul Scholes": 79, "Nicky Butt": 79, "Wes Brown": 48, "Harry Kewell": 58, "Damien Duff": 50,
          "Barry Ferguson": 54, "Gary Naysmith": 56, "Emile Heskey": 74, "Kevin Phillips": 62, "Jorge Cadete": 86, "Pierre van Hooijdonk": 84, "Paolo Di Canio": 84, "Matthias Sammer": 95, "Ronaldo": 97,
          "Dion Dublin": 77, "Gabri Garcia": 45, "Gianluigi Buffon": 78, "Ole Solskjaer": 80, "Colin Hendry": 83, "Tim Flowers": 84, "Neville Southall": 79, "Duncan Ferguson": 81, "Dean Saunders": 75, "Georgi Kinkladze": 80,
          "Francesco Totti": 78, "Paul McGrath": 77, "Ian Rush": 76, "Tony Yeboah": 81, "Peter Beardsley": 84, "Niall Quinn": 74, "Steve Stone": 77, "Juninho": 86}


def roles(p):                           # G; D L R C; M L R C; F
    nm = " ".join(split(p["n"])).strip()
    if nm in WHERE and "goalkeeper" not in p["pos"]:
        return WHERE[nm]
    o, pos = [], p["pos"]
    h = sum(map(ord, p["n"])) * 7
    left = ascii_(p["n"]) in LEFT or (ascii_(p["n"]) not in LEFT and h % 5 == 0)
    side = "L" if left else "R"
    if "goalkeeper" in pos:
        return "GK"
    has = lambda *w: any(k in x for x in pos for k in w)  # noqa: E731
    if ascii_(p["n"]) in CENTRE or has("centre-back", "stopper", "sweeper"):
        o.append("DC")
    if has("full-back", "fullback", "wing-back"):
        o.append("D" + side)
    if has("defender") and not o:
        o.append("DC" if h % 5 < 3 and not (ascii_(p["n"]) in LEFT) else "D" + side)
    if has("winger", "wide", "wing half"):
        o.append("M" + side)
    elif has("midfielder", "midpoint"):
        o.append("MC" if h % 10 < 7 and ascii_(p["n"]) not in LEFT else "M" + side)
    if has("forward", "attacker", "striker") and not (has("wing half", "winger") and 0 <= p["rate"] < 14):
        o.append("FC")
    return " ".join(o) or "MC"


LANDS = {"United Kingdom": None, "Kingdom of the Netherlands": "Holland", "Netherlands": "Holland", "Kingdom of Denmark": "Denmark", "Republic of Ireland": "Ireland", "United States of America": "USA",
         "United States": "USA", "Czech Republic": "Czech Rep.", "Federal Republic of Yugoslavia": "Yugoslavia", "FR Yugoslavia": "Yugoslavia", "Socialist Federal Republic of Yugoslavia": "Yugoslavia",
         "Serbia and Montenegro": "Yugoslavia", "Bosnia and Herzegovina": "Bosnia", "Trinidad and Tobago": "Trinidad", "German Democratic Republic": "Germany", "West Germany": "Germany", "Soviet Union": "Russia",
         "Democratic Republic of the Congo": "Zaire", "People's Republic of China": "China", "Ivory Coast": "Ivory Coast", "Northern Ireland": "N. Ireland", "Saint Kitts and Nevis": "St Kitts", "Serbia": "Yugoslavia",
         "Antigua and Barbuda": "Antigua", "Federation of Bosnia and Herzegovina": "Bosnia", "Republic of the Congo": "Congo", "North Macedonia": "Macedonia",
         "Czechia": "Czech Rep.", "Czechoslovakia": "Czech Rep.", "Canadian": "Canada", "Catalonia": "Spain", "Basque Country": "Spain", "Galicia": "Spain", "Montenegro": "Yugoslavia", "East Germany": "Germany",
         "CIS": "Russia", "Turkey A2": "Turkey", "Northern Cyprus": "Cyprus", "Saint Vincent and the Grenadines": "St Vincent", "British Virgin Islands": "Virgin Is.", "DR Congo": "Zaire", "Netherlands Antilles": "Holland", "Kosovo": "Yugoslavia", "Saint Lucia": "St Lucia", "Zaire": "Zaire"}


def nation(p):
    for c in [p["land"]] + sorted(p["sp"]) + sorted(p["nat"] - {"United Kingdom"}) + sorted(p["bp"]):
        c = LANDS.get(c, c)
        if c and c not in ("Sealand", "Padania", "Aragon", "Enyimba International F.C.") and "nternational" not in c:
            return ascii_(c)[:14]
    return land[p["club"]] if land[p["club"]] in ("England", "Scotland") else "England"


def eleven(l):
    """Its best eleven, in 4-4-2: how strong."""
    g = {"G": [], "D": [], "M": [], "F": []}
    for q in l:
        g[roles(P[q])[0]].append(P[q]["r"])
    t = []
    for k, n in (("G", 1), ("D", 4), ("M", 4), ("F", 2)):
        g[k].sort(reverse=True)
        t += (g[k] + [None] * n)[:n]
    t = [x for x in t if x is not None]
    return sum(t) / len(t) if t else None


out, n = [], 0
for name, q in [(c[2], c[9]) for c in clubs] + [(e[1], next((k for k in short if short[k] == e[1]), None)) for e in europe]:
    l = sorted(squad.get(q, []), key=lambda q: -P[q]["r"])
    if q and l:
        by = strength[q] - eleven(l)
        for x in l:
            P[x]["r"] += max(min(by, 12), -12)
        keep = [x for x in l if roles(P[x]) == "GK"][:3]
        rest = [x for x in l if roles(P[x]) != "GK"]
        young = sorted([x for x in rest[20:] if P[x]["age"] < 21], key=lambda x: -P[x]["peak"])[:6]
        keep += rest[:20] + young + [x for x in rest[20:] if x not in young][:26 - 20 - len(young)]
        for x in sorted(keep, key=lambda x: ("GDMF".index(roles(P[x])[0]), -P[x]["r"])):
            p = P[x]
            a, b = split(p["n"])
            nm = " ".join(split(p["n"])).strip()
            r = SUMMER.get(nm, round(min(max(p["r"], 24), 95)))
            pot = round(min(max(r + (1 if p["age"] < 27 else 0), p["peak"] + (4 if p["age"] < 24 else -2), 30), 99)) if p["age"] < 29 else r
            out.append("%s|%s|%s|%s|%s|%s|%d|%d|%d|%d" % (name, a, b, p["b"], nation(p), roles(p), r, pot, round(p["rate"]) if p["rate"] >= 0 else -1, p["caps"]))
            n += 1
with open(os.path.join(ART, "players.txt"), "w") as f:
    f.write("# Who was where in 1996-97: made by tools/squads.py from Wikidata (CC0); docs/DUNFERMLINE.md.\n"
            "# club | first name | surname | born | plays for | positions | now (an estimate, of 100) | could be | goals in 100 games (-1: too few to say) | caps, all told\n")
    f.write("\n".join(out) + "\n")
print(n, "players;", len({x.split("|")[0] for x in out}), "clubs")
cnt = collections.Counter(x.split("|")[0] for x in out)
print("few:", [(c[2], cnt[c[2]]) for c in clubs if cnt[c[2]] < 16], [(e[1], cnt[e[1]]) for e in europe if cnt[e[1]] < 16])
