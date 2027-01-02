"""Who plays in Route One: twenty-four countries, and Dunfermline. The players
are all made up, and most of them should not be allowed out. teams.py writes
teams.gen.h. how: which squares of the shirt are the second colour (u: up and
down, v: across, uv: none); ratings are pace, skill, shot, tackle, keeper."""
W, K, R, B, N, G, Y, O, S = (240, 240, 244), (30, 30, 36), (204, 36, 42), (36, 78, 190), (28, 40, 96), (24, 120, 62), (252, 214, 44), (244, 122, 28), (120, 184, 236)
M, LG = (128, 24, 48), (40, 160, 80)
LIGHT, MIX, DARK = 0, 1, 2

TEAMS = [
    # name, short, shirt, second, how, sleeves, shorts, trim, socks, turnover, goalkeeper, skins, (ratings), shape, line, players from the goalkeeper up
    ("Dunfermline", "DUN", W, K, "u", W, K, W, K, W, LG, LIGHT, (6, 6, 7, 8, 7), 0, "Here because of a clerical error",
     "Tattie Broon,Big Shug,Wee Shug,Other Shug,Hamish Haar,Dod Pittencrieff,Abbot Smythe,Tam Linen,Rab Drookit,Andra Steel,Pars McGinty"),
    ("Scotland", "SCO", N, W, "", N, W, N, R, N, Y, LIGHT, (6, 5, 6, 8, 6), 0, "Home before the postcards",
     "Neeps,McSporran,Haggarty,Dreich,Shoogle,Bunnet,Crannog,Tablet,Clootie,Midgie,Bampot"),
    ("England", "ENG", W, N, "", W, N, W, W, N, Y, MIX, (7, 6, 7, 7, 7), 0, "Will mention 1966 shortly",
     "Brolly,Queue,Crumpet,Bungalow,Drizzle,Marmalade,Cardigan,Roundabout,Thermos,Biscuit,Trousers"),
    ("Wales", "WAL", R, W, "", R, R, W, R, W, G, LIGHT, (6, 5, 7, 6, 6), 2, "Best anthem. Not in doubt",
     "Jones the Gloves,Jones,Other Jones,Jones Bach,Leek,Davies the Left,Rarebit,Jones the Jones,Coracle,Cawl,Bungee"),
    ("N. Ireland", "NIR", G, W, "", G, W, G, G, W, Y, LIGHT, (6, 5, 5, 8, 7), 3, "Will kick anything, twice",
     "Soda Farl,McGlinty,Wheesht,Boke,Hallion,Dander,McSlabber,Fadge,Scundered,Quare,Yoke"),
    ("Ireland", "IRL", LG, W, "", LG, W, LG, LG, W, Y, LIGHT, (6, 6, 6, 7, 8), 3, "The noise is their supporters",
     "O'Dear,O'Shea'll,Spud,Boreen,O'Blimey,Craic,Shillelagh,O'Really,Barmbrack,Gob,O'Yes"),
    ("Brazil", "BRA", Y, G, "", Y, B, W, W, G, LG, MIX, (9, 10, 9, 6, 7), 5, "Have not heard of defending",
     "Cafezinho,Guarana,Feijao,Pandeiro,Coxinha,Sambinha,Bossa,Caju,Abacaxi,Carnaval,Brigadeiro"),
    ("Argentina", "ARG", W, S, "u", S, K, W, W, S, LG, LIGHT, (8, 9, 8, 7, 6), 0, "Lovely. Mind your ankles",
     "Asado,Empanada,Gaucho,Choripan,Bandoneon,Mate,Alfajor,Tango,Pampa,Milonga,Chimichurri"),
    ("Germany", "GER", W, K, "", W, K, W, W, K, LG, LIGHT, (8, 8, 8, 9, 9), 2, "You know how this ends",
     "Handschuh,Schnitzel,Kugelschreiber,Kartoffel,Staubsauger,Autobahn,Zeitplan,Pumpernickel,Regenschirm,Doppelpunkt,Feierabend"),
    ("Italy", "ITA", B, W, "", B, W, B, B, W, (150, 150, 160), LIGHT, (7, 9, 8, 10, 8), 4, "One nil, and then a nap",
     "Lucchetto,Gorgonzola,Tagliatelle,Pancetta,Radicchio,Espresso,Ombrello,Tiramisu,Motorino,Pistacchio,Stracciatella"),
    ("France", "FRA", B, W, "", B, W, R, R, B, Y, MIX, (8, 9, 7, 7, 8), 3, "Superb until lunch",
     "Parapluie,Baguette,Camembert,Croissant,Pamplemousse,Bof,Chanson,Velo,Cornichon,Ooh La La,Moustache"),
    ("Spain", "ESP", R, Y, "", R, B, Y, K, R, LG, LIGHT, (8, 9, 7, 7, 8), 1, "Four hundred passes, no shots",
     "Gazpacho,Churro,Siesta,Chorizo,Azulejo,Castanets,Manana,Paella,Sangria,Flamenco,Ole"),
    ("Portugal", "POR", R, G, "", R, G, R, R, G, Y, MIX, (8, 9, 7, 6, 7), 1, "Falls over beautifully",
     "Azulejos,Bacalhau,Sardinha,Pastel,Cortica,Fado,Galao,Caravela,Piripiri,Saudade,Custard"),
    ("Netherlands", "NED", O, W, "", O, W, O, O, W, (90, 90, 200), MIX, (9, 10, 8, 7, 8), 1, "Not currently speaking",
     "Van der Dyke,Stroopwafel,Gouda,Klompen,Fietspad,Windmolen,Hagelslag,Van Tulp,Poffertje,Bitterbal,Gezellig"),
    ("Belgium", "BEL", R, K, "", R, R, K, R, Y, LG, LIGHT, (7, 7, 7, 7, 9), 0, "Chips: better than yours",
     "Gaufre,Praline,Mosselpan,Frietje,Saxophone,Trappist,Comic,Spijker,Waffel,Mayonnaise,Surreal"),
    ("Sweden", "SWE", Y, B, "", Y, B, Y, Y, B, LG, LIGHT, (7, 7, 8, 7, 8), 0, "Supplied with its own spanner",
     "Flatpak,Allenkey,Smorgas,Knackebrod,Sauna,Lagom,Kottbullar,Skruv,Lingon,Fika,Hylla"),
    ("Denmark", "DEN", R, W, "", R, W, R, R, W, Y, LIGHT, (7, 7, 7, 7, 9), 2, "Came straight from the beach",
     "Smorrebrod,Hygge,Brick,Pastry,Longship,Rugbrod,Duvet,Kringle,Havfrue,Snaps,Wienerbrod"),
    ("Norway", "NOR", R, N, "", R, W, N, N, W, Y, LIGHT, (7, 5, 7, 8, 8), 3, "The long ball, in a jumper",
     "Fjord,Brunost,Ski,Genser,Lutefisk,Troll,Hytte,Tur,Moose,Kvikk,Longball"),
    ("Poland", "POL", W, R, "", W, R, W, W, R, Y, LIGHT, (6, 6, 7, 7, 7), 0, "Dumplings at half time",
     "Pierogi,Bigos,Kielbasa,Ogorek,Barszcz,Szczotka,Parasol,Zurek,Golabki,Sernik,Kompot"),
    ("Romania", "ROM", Y, B, "", Y, Y, B, Y, R, LG, LIGHT, (7, 8, 7, 6, 6), 2, "One genius and ten friends",
     "Mamaliga,Sarmale,Ciorba,Papanasi,Cozonac,Castle,Zacusca,Fluier,Polenta,Genie,Brinza"),
    ("Nigeria", "NGA", G, W, "", G, G, W, G, W, O, DARK, (10, 7, 8, 7, 6), 5, "Very fast. No, faster than that",
     "Jollof,Suya,Puffpuff,Danfo,Agbada,Talking Drum,Chinchin,Plantain,Highlife,Zoom,Zoom Zoom"),
    ("Cameroon", "CMR", LG, Y, "", LG, R, Y, Y, LG, S, DARK, (9, 7, 7, 8, 6), 0, "Corner flag: be worried",
     "Ndole,Makossa,Beignet,Koki,Balafon,Bikutsi,Plantain,Mbongo,Achu,Wiggle,Flagpole"),
    ("USA", "USA", W, R, "u", B, B, W, W, R, Y, MIX, (8, 5, 6, 7, 8), 0, "Hosts. Calls it something else",
     "Goaltender,Sidewalk,Burger,Turnpike,Denim,Bagel,Timeout,Overtime,Jaywalk,Popcorn,Quarterback"),
    ("Mexico", "MEX", LG, W, "", LG, W, LG, R, W, (250, 90, 180), LIGHT, (8, 7, 7, 6, 8), 1, "The goalkeeper designs the shirts",
     "Neon,Taco,Pinata,Sombrero,Guacamole,Mariachi,Jalapeno,Tamal,Churro,Quesadilla,Salsa"),
    ("Japan", "JPN", B, W, "", B, W, B, B, W, LG, LIGHT, (9, 8, 6, 6, 6), 0, "Will tidy up after you",
     "Umbrella,Bento,Karaoke,Origami,Sudoku,Tempura,Arcade,Ramen,Futon,Pachinko,Bullet Train"),
]
FLAGS = {                                       # three bands across or down, or something of its own
    "DUN": ("u", W, K), "SCO": ("x", B, W), "ENG": ("+", W, R), "WAL": ("wal",), "NIR": ("v", G, W, G), "IRL": ("h", LG, W, O), "BRA": ("bra",), "ARG": ("v", S, W, S), "GER": ("v", K, R, Y),
    "ITA": ("h", LG, W, R), "FRA": ("h", B, W, R), "ESP": ("v", R, Y, Y, R), "POR": ("h", G, G, R, R, R), "NED": ("v", R, W, B), "BEL": ("h", K, Y, R), "SWE": ("n", B, Y), "DEN": ("n", R, W), "NOR": ("n", R, W, N),
    "POL": ("v", W, R), "ROM": ("h", B, Y, R), "NGA": ("h", G, W, G), "CMR": ("cmr",), "USA": ("usa",), "MEX": ("h", G, W, R), "JPN": ("jpn",)}


def flag(k):
    import numpy as np
    w, h = 24, 16
    a = np.zeros((h, w, 3), np.uint8)
    y, x = np.mgrid[0:h, 0:w]
    f = FLAGS[k]
    if f[0] in "hv" and len(f[0]) == 1:
        n = len(f) - 1
        a[:] = np.array(f[1:], np.uint8)[(x * n // w) if f[0] == "h" else (y * n // h)]
    elif f[0] == "u":
        a[:] = np.array(f[1:], np.uint8)[x // 4 % 2]
    elif f[0] == "x":
        a[:] = f[1]
        a[(abs(x * 2 - (w - 1)) * h - abs(y * 2 - (h - 1)) * w).__abs__() < 60] = f[2]
    elif f[0] == "+":
        a[:] = f[1]
        a[6:10] = f[2]
        a[:, 10:14] = f[2]
    elif f[0] == "n":
        a[:] = f[1]
        a[6:10] = a[:, 7:11] = f[2]
        if len(f) > 3:
            a[7:9] = a[:, 8:10] = f[3]
    elif f[0] == "wal":
        a[:8], a[8:] = W, LG
        for r, t in enumerate((".....#......##..", "..#.###...####..", ".##..####.##.##.", "..########...##.", "....########.#..", "...##.####.###..", "..##..#..##.....", ".....##...##....")):
            for c, q in enumerate(t):
                if q == "#":
                    a[r + 4, c + 4] = R
    elif f[0] == "bra":
        a[:] = (20, 140, 70)
        a[abs(x - 11.5) / 10 + abs(y - 7.5) / 6.5 < 1] = Y
        a[(x - 11.5) ** 2 + (y - 7.5) ** 2 < 13] = (30, 50, 140)
        a[7, 9:13] = W
    elif f[0] == "jpn":
        a[:] = W
        a[(x - 11.5) ** 2 + (y - 7.5) ** 2 < 21] = R
    elif f[0] == "cmr":
        a[:] = np.array((LG, R, Y), np.uint8)[x * 3 // w]
        a[6:10, 11:13] = a[7:9, 10:14] = Y
    elif f[0] == "usa":
        a[:] = np.array((R, W), np.uint8)[y // 2 % 2]
        a[:8, :11] = N
        a[1:8:2, 1:11:2] = W
    a[0], a[-1], a[:, 0], a[:, -1] = (a[0] * .72), (a[-1] * .6), (a[:, 0] * .72), (a[:, -1] * .6)
    return a


def header(path):
    hx = lambda c: "0x%02x%02x%02x" % tuple(c)
    o = ["/* made by apps/routeone/teams.py */", "enum { TEAMS = %d };" % len(TEAMS),
         "struct team { const char *name, *tla, *line; uint32_t kit[9]; uint8_t how, skins, rate[5], shape; const char *men[11]; };", "static const struct team teams[TEAMS] = {"]
    for t in TEAMS:
        name, tla, sh, two, how, sl, so, tr, sk, tu, gk, skins, rate, shape, line, men = t
        men = men.split(",")
        assert len(men) == 11 and len(set(men)) == 11, name
        assert all(len(m) <= 16 for m in men), men
        o.append('    { "%s", "%s", "%s", { %s }, %d, %d, { %s }, %d, { %s } },' % (name, tla, line, ", ".join(hx(c) for c in (sh, two, sl, so, tr, sk, tu, gk, sh)), ("u" in how) | ("v" in how) * 2, skins, ", ".join(map(str, rate)), shape, ", ".join('"%s"' % m for m in men)))
    o.append("};")
    s = "\n".join(o) + "\n"
    import os
    if not os.path.exists(path) or open(path).read() != s:
        open(path, "w").write(s)
