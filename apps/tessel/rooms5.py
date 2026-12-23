"""The places of the last two parts (original; docs/TESSEL.md): where Mr.
Sable was, where he hid, what he wanted, and the Great Clock."""
from rooms import *  # noqa: F401,F403

IRON = 0x4c545c


def gear(p, x, y, r, c=BRASS, teeth=None, spokes=5, turn=0.0):
    teeth = teeth or max(8, int(r * 1.3))
    d, a = np.hypot(XX + .5 - x, YY + .5 - y), np.arctan2(YY + .5 - y, XX + .5 - x) + turn
    m = d < r + (np.sin(a * teeth) > 0) * 1.8
    p.fill(m, c), p.mul(m & (d > r - 1.5), .8), p.mul(m & (XX + YY < x + y - r * .7), 1.25)
    if r > 5:
        hole = (d < r * .74) & (d > r * .26) & (np.abs(np.sin(a * spokes / 2)) > 2.6 / np.maximum(d, 1))
        p.mul(hole, .22)
    p.fill(p.oval(x, y, max(1.6, r * .16), max(1.6, r * .16)), 0x2c2420), p.dot(x, y, 0xf0d888)


def cell():
    """Cell Four: cream above, green below, and nobody in it."""
    p = Pic(0x505868)
    b = Box(p, 44, 276, 2, 96)
    p.fill(b.ceil, 0x3c4044)
    for m, k in ((b.back, 1), (b.lw, .72), (b.rw, .6)):
        p.fill(m, rgb(0xc8c0a0) * k, .05, CLOUD, .15), p.fill(m & (YY > 52), rgb(0x4c7460) * k, .05, CLOUD, .15), p.fill(m & (YY >= 51) & (YY < 53), rgb(0x2c3c34) * k)
        brick = m & ((YY % 9 == 0) | ((XX + (YY // 9 % 2) * 10) % 20 == 0))
        p.mul(brick, .86)
    b.tiles(0x6c6c70, 0x5c5c62, .9)
    # a high barred window, and the moon in it
    p.box(134, 12, 48, 26, 0x9c9880, .7, 1.4), p.ramp(p.rect(138, 16, 40, 18), 0x101c3c, 0x3c4c70), p.fill(p.oval(166, 23, 4, 4), 0xf4f4e0), p.shine(166, 23, 26, 0x90a0c8, .4)
    for x in range(142, 178, 7):
        p.vline(x, 16, 18, 0x20242c), p.vline(x + 1, 16, 18, 0x6c7480)
    # the bunk upon its chains
    p.line(54, 60, 50, 90, 0x3c4048, 2), p.line(124, 60, 128, 90, 0x3c4048, 2), p.shadow(90, 116, 48, 6)
    p.box(48, 90, 84, 8, 0x8c7458), p.wood(48, 97, 84, 5, 0x5c4030), p.fill(p.rect(52, 102, 4, 13), 0x4c3428), p.fill(p.rect(124, 102, 4, 13), 0x4c3428), p.fill(p.poly((50, 90), (54, 84), (72, 84), (74, 90)), 0xd8d4c8), p.fill(p.poly((80, 91), (88, 86), (128, 87), (130, 97), (82, 97)), 0x8c5c54, .08), p.hline(84, 94, 46, 0xc8a890)
    p.front(p.rect(48, 84, 84, 31) & ((YY < 102) | (XX < 56) | (XX > 123)), 114)
    # five strokes, and five, and three: a man who counts
    for g in range(3):
        for i in range(4 if g < 2 else 3):
            p.vline(84 + g * 14 + i * 2, 62, 7, 0xe0dcc0)
        if g < 2:
            p.line(83 + g * 14, 68, 92 + g * 14, 62, 0xe0dcc0)
    # table, plate, cake with a file-shaped hole
    p.shadow(184, 118, 24, 5), p.wood(162, 94, 44, 4, 0x7c5438), p.wood(165, 98, 4, 18, 0x5c3c28, True), p.wood(199, 98, 4, 18, 0x5c3c28, True)
    p.fill(p.oval(176, 93, 10, 2.6), 0xd8dce0), p.fill(p.poly((168, 92), (169, 85), (184, 85), (184, 92)), 0xa86c38), p.fill(p.rect(168, 84, 17, 3), 0xf0e0d8), p.fill(p.rect(175, 86, 4, 6), 0x20140c), p.fill(p.rect(193, 87, 6, 7), 0xc0c8d0), p.dot(199, 90, 0xc0c8d0)
    p.front(p.rect(162, 84, 44, 32) & ((YY < 98) | (XX < 169) | (XX > 198)), 117)
    # the iron door standing open, the corridor, and its clock
    p.fill(p.rect(222, 20, 42, 76), 0x24282c), p.ramp(p.rect(225, 23, 36, 73), 0xb0a480, 0x6c6450), p.fill(p.rect(225, 60, 36, 36), 0x3c5c50), p.fill(p.poly((225, 96), (225, 90), (261, 90), (261, 96)), 0x54545c)
    wallclock(p, 243, 38, 8, (6, 22), 0x3c3c44)
    p.box(262, 16, 13, 86, IRON, 1.5), p.box(264, 34, 8, 6, 0x20242c)
    for y in range(22, 100, 12):
        p.dot(264, y, 0xa0a8b0), p.dot(272, y, 0xa0a8b0)
    p.fill(p.poly((18, 128), (32, 128), (30, 142), (20, 142)), 0x7c848c), p.hline(18, 128, 14, 0xc0c8d0)
    p.lamp(243, 30, 100, 0xffe0a0, 1.0), p.lamp(150, 20, 190, 0xf0e8c8, .95), p.lamp(90, 70, 90, 0xb0c0d8, .35)
    return p


def theatre():
    """Behind the scenes at the Palladrome."""
    p = Pic(0x4c4460)
    p.fill(p.rect(0, 0, W, 102), 0x2c2838, .05, STREAKV, .3)
    p.fill(p.rect(0, 100, W, 44), 0x6c4c38, .05, STREAK, .4), p.mul(p.rect(0, 100, W, 44) & (YY % 7 == 0), .6)
    # painted scenery from behind and from before: a palace, and its battens
    p.fill(p.poly((36, 100), (36, 34), (62, 14), (92, 34), (92, 100)), 0xa89474, .05, CLOUD, .2)
    for q in ((36, 60, 92, 60), (62, 14, 62, 100), (36, 100, 62, 60), (62, 60, 92, 100)):
        p.line(*q, 0x6c4c30, 3)
    p.fill(p.rect(206, 22, 66, 78), 0xd87850), p.fill(p.rect(206, 22, 66, 20), 0x5878c0)
    for i, x in enumerate((214, 232, 250)):
        p.fill(p.rect(x, 52, 14, 48) | p.oval(x + 7, 52, 7, 9), 0x3c2858), p.fill(p.rect(x + 2, 40 - i % 2 * 6, 10, 5) | p.oval(x + 7, 38 - i % 2 * 6, 7, 6), 0xf0c050)
    p.mul(p.rect(206, 22, 66, 78) & (XX % 13 == 0), .85)
    # the great curtain at either side, ropes, sandbags
    for x0, x1, k in ((0, 34, 1), (288, 320, .8)):
        m = p.rect(x0, 0, x1 - x0, 126)
        p.fill(m, rgb(0xa02c3c) * k), p.px.__setitem__(m, (p.px * (1 + .4 * np.sin(XX * .9))[..., None])[m]), p.fill(p.rect(x0, 121, x1 - x0, 5), 0xe0b050)
    p.front(p.rect(288, 0, 32, 126), 130)
    for x, y in ((104, 52), (196, 40), (278, 60)):
        p.vline(x, 0, y, 0xb8a078), p.fill(p.oval(x, y + 5, 4, 7), 0x8c7c5c), p.hline(x - 2, y - 1, 5, 0x4c3c28)
    p.wood(0, 4, 320, 3, 0x54402c), p.wood(34, 10, 254, 2, 0x54402c)
    # the vanishing cabinet, with stars on
    p.shadow(144, 114, 32, 6), p.box(120, 28, 48, 82, 0x2c3c8c, 1.5), p.box(117, 24, 54, 6, 0xd8a848), p.box(117, 108, 54, 6, 0xd8a848)
    p.panel(124, 34, 19, 70, 0), p.panel(145, 34, 19, 70, 0)
    for x, y, r in ((133, 44, 3), (154, 58, 4), (131, 72, 4), (156, 86, 3), (134, 94, 2), (152, 40, 2)):
        for a in range(5):
            p.line(x, y, x + r * 1.5 * math.sin(a * 1.2566), y - r * 1.5 * math.cos(a * 1.2566), 0xf8e070)
    p.fill(p.oval(142, 70, 1.5, 1.5), 0xf0d060), p.fill(p.oval(146, 70, 1.5, 1.5), 0xf0d060)
    p.front(p.rect(117, 24, 54, 90), 113)
    # the box of swords; a cage of doves; a top hat on a stand; the trap
    p.shadow(66, 124, 28, 5), p.box(42, 100, 48, 22, 0xb03048, 1.4), p.box(40, 97, 52, 4, 0xe0b050)
    for i, x in enumerate((50, 60, 70, 80)):
        p.line(x + 4, 82 - i % 2 * 3, x, 97, 0xd0d8e8, 2), p.line(x + 1, 84 - i % 2 * 3, x + 8, 86 - i % 2 * 3, 0xe0b050, 2)
    p.front(p.rect(40, 78, 52, 45) & ((YY > 96) | (p.px.sum(2) > 480)), 123)
    p.shadow(262, 122, 16, 4), p.wood(254, 100, 16, 3, 0x5c3c28), p.fill(p.rect(260, 103, 4, 18), 0x5c3c28), p.fill(p.oval(262, 86, 11, 13) & (YY < 100), 0x4c5468)
    for x in range(252, 274, 3):
        p.fill(p.rect(x, 76, 1, 24) & p.oval(262, 86, 11, 13), 0xe0c060)
    p.fill(p.oval(258, 93, 4, 3), 0xf8f8ff), p.fill(p.oval(261, 90, 2, 2), 0xf8f8ff), p.dot(263, 90, 0xe08040), p.fill(p.oval(267, 95, 3.6, 2.6), 0xe0e4f4)
    p.front(p.rect(250, 73, 24, 49) & ((YY < 103) | ((XX > 259) & (XX < 264))), 121)
    p.fill(p.poly((176, 124), (222, 124), (228, 136), (172, 136)), 0x4c3424), p.fill(p.poly((180, 126), (219, 126), (223, 134), (177, 134)), 0x140c10), p.line(184, 126, 182, 134, 0x8c6840), p.line(196, 126, 195, 134, 0x8c6840), p.hline(183, 130, 13, 0x8c6840)
    # the working light
    p.vline(180, 0, 12, 0x201c24), p.fill(p.poly((172, 18), (177, 12), (183, 12), (188, 18)), 0x3c4c44), p.fill(p.oval(180, 19, 4, 2), 0xfff4c0)
    p.lamp(180, 20, 200, 0xffe0a8, 1.35), p.shine(180, 20, 40, 0xffd890, .4), p.lamp(40, 110, 90, 0xd06080, .5), p.lamp(300, 60, 90, 0x7060c0, .7)
    return p


def tube():
    """Crickle Lane: shut in 1907, and swept every night since."""
    p = Pic(0x3c4858)
    p.fill(p.rect(0, 0, W, 100), 0xd0ccb4)
    tile = p.rect(0, 0, W, 100)
    p.mul(tile & ((XX % 8 == 0) | (YY % 5 == 0)), .82)
    p.fill(tile & (((YY >= 14) & (YY < 18)) | ((YY >= 84) & (YY < 90))), 0x2c5c4c), p.fill(tile & (YY < 6), 0x34383c)
    r = np.random.RandomState(9)
    for i in range(46):             # tiles that have gone
        p.fill(p.rect(r.randint(40) * 8 + 1, r.randint(4, 17) * 5 + 1, 7, 4), (0x8c8878, 0x5c5850)[r.randint(2)])
    p.fill(p.rect(0, 100, W, 44), 0x6c6864, .08, CLOUD, .3), p.mul(p.rect(0, 100, W, 44) & (((XX - 150) * 30 // np.maximum(YY - 60, 1)) % 16 == 0), .8), p.fill(p.rect(0, 139, W, 5), 0xd8d0b8), p.mul(p.rect(0, 138, W, 1), .5)
    # the mouth of the tunnel
    m = p.oval(318, 62, 62, 62) & (YY < 118)
    p.fill(p.oval(318, 62, 68, 68) & (YY < 118), 0x7c7464), p.ramp(m, 0x04060c, 0x141820)
    for k in range(1, 6):
        d = np.hypot((XX - 318), (YY - 62) * 1.0)
        p.fill(m & (np.abs(d - k * 11) < .7), 0x202830)
    p.fill(p.rect(262, 112, 58, 6) & m, 0x343028), p.hline(270, 112, 50, 0x8c8c94)
    # the name of the place
    p.box(108, 24, 92, 18, 0x20344c, 1.6), p.box(111, 27, 86, 12, 0xf0ece0, 1, .9), tiny(p, 131, 30, "CRICKLE", 0x20344c), tiny(p, 163, 30, "LANE", 0x20344c)
    # bills twenty years old
    for x, y, c, d, t in ((66, 28, 0xc8a870, 0x5c2c24, "1907"), (214, 30, 0x9cb0a0, 0x24404c, "SOAP")):
        p.box(x, y, 28, 38, c), tiny(p, x + 7, y + 5, t, d), p.fill(p.oval(x + 14, y + 20, 6, 7), d), p.hline(x + 5, y + 31, 18, d), p.fill(p.poly((x + 28, y), (x + 20, y), (x + 28, y + 9)), 0x8c8878)
    # a machine for penny tickets, a barrier
    p.shadow(44, 104, 16, 4), p.box(32, 48, 24, 54, 0x9c3434, 1.5), p.box(29, 44, 30, 6, 0xc04840), p.fill(p.rect(36, 54, 16, 9), 0xf0e4b8), tiny(p, 40, 56, "1D", 0x802020), p.fill(p.rect(43, 68, 2, 5), 0x18141c), p.box(37, 80, 14, 8, 0x30202c)
    for x in (74, 98):
        p.shadow(x + 3, 116, 7, 2), p.box(x, 90, 7, 26, IRON, 1.6)
    p.fill(p.rect(81, 96, 17, 3), 0xb88c40), p.fill(p.rect(81, 106, 17, 3), 0xb88c40)
    p.front(p.rect(74, 90, 31, 26) & ((XX < 81) | (XX > 97) | ((YY > 95) & (YY < 99)) | ((YY > 105) & (YY < 109))), 116)
    # somebody's camp: a folding bed with square corners, a crate, a lamp, a drawing
    p.shadow(228, 120, 36, 5), p.fill(p.poly((196, 103), (262, 103), (260, 111), (198, 111)), 0xc87058), p.hline(198, 107, 62, 0xf0d890), p.hline(198, 111, 62, 0x5c3020), p.hline(197, 112, 64, 0x9c7048), p.fill(p.poly((196, 104), (212, 101), (214, 106), (197, 108)), 0xe8e4d8), p.line(200, 111, 212, 121, 0x7c5c3c, 2), p.line(212, 111, 200, 121, 0x7c5c3c, 2), p.line(246, 111, 258, 121, 0x7c5c3c, 2), p.line(258, 111, 246, 121, 0x7c5c3c, 2)
    p.front(p.rect(196, 101, 66, 21) & ((YY < 111) | (XX < 213) | (XX > 245)), 121)
    p.shadow(166, 116, 18, 4), p.wood(152, 96, 28, 19, 0x9c7848), p.mul(p.rect(152, 96, 28, 19) & (YY % 6 == 0), .6), p.fill(p.poly((155, 97), (158, 93), (172, 93), (173, 97)), 0xd8e4f0), p.line(159, 96, 168, 94, 0x2c8050), p.box(174, 85, 5, 11, 0x3c3c44), p.fill(p.rect(175, 87, 3, 7), 0xffe0a0)
    p.front(p.rect(152, 85, 28, 31) & ((YY > 95) | (XX > 173) | (YY > 92)), 115)
    p.box(96, 0, 4, 8, 0x3c3c44), p.fill(p.poly((86, 14), (92, 8), (104, 8), (110, 14)), 0x4c6054), p.fill(p.oval(98, 15, 5, 2), 0xf4f4c8)
    p.lamp(98, 16, 170, 0xe8f0c8, 1.3), p.shine(98, 16, 34, 0xc8e0a0, .35), p.lamp(176, 90, 100, 0xffc470, 1.0), p.shine(176, 90, 28, 0xffb860, .45)
    return p


def vaultdoor(p, cx, cy, r, c=0x8c98a8):
    d, a = np.hypot(XX + .5 - cx, YY + .5 - cy), np.arctan2(YY + .5 - cy, XX + .5 - cx)
    p.fill(d < r + 5, 0x4c5058), p.mul((d < r + 5) & (XX + YY < cx + cy - r * .9), 1.4), p.fill(d < r, c, .03, CLOUD, .1), p.mul(d < r, .8), p.mul((d < r) & (d > r - 2), 1.45), p.mul((d < r * .72) & (d > r * .72 - 1.6), .55), p.mul((d < r * .72 - 1.6) & (d > r * .72 - 3), 1.4)
    p.mul((d < r) & (np.abs(((a * 3 / np.pi) % 1) - .5) < .16), 1.25)
    for k in range(12):
        t = k * math.pi / 6
        p.fill(p.oval(cx + r * .86 * math.cos(t), cy + r * .86 * math.sin(t), max(1.3, r * .05), max(1.3, r * .05)), 0xd8e0e8)
    for k in range(5):              # the wheel
        t = k * 2 * math.pi / 5 + .3
        p.line(cx, cy, cx + r * .42 * math.cos(t), cy + r * .42 * math.sin(t), 0xe0b858, 2 if r > 20 else 1), p.fill(p.oval(cx + r * .42 * math.cos(t), cy + r * .42 * math.sin(t), 2, 2), 0xf8dc80)
    p.fill(p.oval(cx, cy, r * .12 + 1, r * .12 + 1), 0xa87830)


def works():
    """Marchbanks Patent Time-Locks, the showroom."""
    p = Pic(0x5c5c60)
    b = Box(p, 18, 302, 6, 94)
    p.fill(b.ceil, 0x54504c)
    b.paper(b.back, 0x8c9c94, 0x7c8c84, "plain"), p.fill(b.lw, 0x6c7c74), p.fill(b.rw, 0x5c6c64)
    b.wainscot(0x54443c, 26), b.boards(0x7c5c40)
    # the yard and its saw-toothed roofs, by night
    p.box(118, 14, 84, 44, 0x3c3430, 1.3), p.ramp(p.rect(122, 18, 76, 36), 0x182040, 0x545c7c)
    for i in range(5):
        p.fill(p.poly((122 + i * 16, 54), (122 + i * 16, 38), (137 + i * 16, 46), (137 + i * 16, 54)), 0x202434), p.fill(p.poly((123 + i * 16, 50), (123 + i * 16, 42), (127 + i * 16, 44), (127 + i * 16, 50)), 0xe8a850)
    p.fill(p.rect(172, 22, 6, 26), 0x202434), p.fill(p.rect(171, 21, 8, 2), 0x343848)
    for x in (147, 172):
        p.vline(x, 18, 36, 0x3c3430), p.vline(x + 1, 18, 36, 0x6c5c50)
    # the big one, cut open to show how clever it is
    p.shadow(66, 116, 44, 7), p.box(24, 104, 84, 12, 0x4c4038, 1.5), vaultdoor(p, 66, 68, 36)
    for x, y, r in ((58, 60, 8), (71, 67, 6), (62, 74, 6)):
        gear(p, x, y, r)
    p.front((np.hypot(XX - 66, YY - 68) < 41) | p.rect(24, 104, 84, 12), 115)
    # little ones along a shelf
    p.wood(214, 34, 78, 3, 0x6c4c34), p.wood(214, 62, 78, 3, 0x6c4c34)
    for i, (x, y) in enumerate(((220, 20), (240, 20), (260, 20), (278, 20), (222, 48), (244, 48), (268, 48))):
        p.box(x, y, 12, 14, (0x5c6c7c, 0x3c5c4c, 0x7c4c40, 0x54545c)[i % 4], 1.5), p.fill(p.oval(x + 6, y + 7, 3.5, 3.5), 0xe8e0c8), p.vline(x + 6, y + 5, 3, 0x201820)
    # the drawing-board, the desk, the trial lock upon it
    p.shadow(150, 114, 26, 5), p.line(134, 114, 142, 84, 0x6c4830, 2), p.line(166, 114, 158, 84, 0x6c4830, 2), p.fill(p.poly((126, 92), (174, 92), (170, 66), (130, 66)), 0x5c7ca8), p.mul(p.poly((126, 92), (174, 92), (170, 66), (130, 66)) & ((XX % 6 == 0) | (YY % 6 == 0)), 1.2), p.fill((np.abs(np.hypot(XX - 148, YY - 79) - 9) < .8), 0xf0f8ff), p.fill((np.abs(np.hypot(XX - 160, YY - 77) - 5) < .8), 0xf0f8ff), p.wood(126, 92, 48, 3, 0x8c6440)
    p.front(p.rect(126, 66, 48, 49) & ((YY < 95) | (np.abs(XX - 140) < 4) | (np.abs(XX - 160) < 4)), 113)
    p.shadow(238, 124, 46, 6), p.wood(196, 98, 84, 5, 0x8c5c38), p.wood(200, 103, 24, 20, 0x6c4428), p.wood(252, 103, 24, 20, 0x6c4428), p.fill(p.rect(224, 103, 28, 14), 0x34201c)
    p.box(204, 80, 22, 18, 0x54606c, 1.7), p.fill(p.oval(215, 89, 7, 7), 0xf0e8d0), p.vline(215, 84, 5, 0x201820), p.hline(215, 89, 4, 0x201820), p.fill(p.rect(236, 95, 16, 3), 0xf0ece0), p.box(258, 92, 14, 6, 0x9c3838), tablelamp(p, 272, 98, 0x3c6c8c)
    p.front(p.rect(196, 78, 84, 46) & ((YY > 97) | (XX < 227) | ((XX > 235) & (YY > 91))), 122)
    p.vline(110, 0, 6, 0x201c20), p.lamp(160, 10, 210, 0xfff0d0, 1.05), p.lamp(272, 84, 70, 0xffd8a0, .7), p.lamp(66, 60, 70, 0xc0d8f0, .5)
    door(p, 2, 24, 14, 90, 0x5c4434)
    return p


def bank():
    """The strong-room of the Threadneedle and Overseas: one door."""
    p = Pic(0x54505c)
    b = Box(p, 24, 296, 0, 98)
    for m, k in ((b.back, 1), (b.lw, .7), (b.rw, .6)):
        p.fill(m, rgb(0xb0a898) * k, .04, noise(77, 9, cellx=22), .35), p.mul(m & (np.abs(noise(78, 12, cellx=20) - .5) < .018), .7)
        p.mul(m & ((YY % 24 == 0) | ((XX + YY // 24 % 2 * 20) % 40 == 0)), .8)
    b.tiles(0xc8c0b0, 0x4c4854, .8)
    for x in (34, 82, 226, 274):    # pilasters
        p.box(x - 7, 8, 16, 90, 0xc8bca4, 1.35), p.box(x - 10, 4, 22, 7, 0xd8b060), p.box(x - 10, 90, 22, 8, 0x8c8070)
        for k in (-3, 1, 5):
            p.mul(p.rect(x + k, 12, 1, 77), .72)
    p.fill(p.rect(24, 0, 272, 4), 0x8c7848)
    p.shadow(156, 104, 60, 7), vaultdoor(p, 155, 52, 44, 0xa0acbc), p.box(196, 42, 8, 8, 0x6c747c), p.box(196, 62, 8, 8, 0x6c747c)
    p.box(132, 1, 46, 8, 0xd8b058), tiny(p, 137, 3, "NINE", 0x3c2818), tiny(p, 157, 3, "FRI", 0x3c2818)
    # the wire that comes from Westminster, in its pipe, and a lamp
    p.fill(p.rect(212, 0, 3, 50), 0xb06c40), p.vline(212, 0, 50, 0xe8a870), p.box(207, 48, 13, 16, 0x3c4048, 1.6), p.fill(p.oval(213, 55, 3, 3), 0xe03028), p.shine(213, 55, 10, 0xff3020, .5)
    # the guard's corner: a chair, a table, a gas ring with nothing on it
    p.shadow(262, 122, 26, 5), p.wood(246, 98, 32, 4, 0x7c5030), p.wood(249, 102, 3, 19, 0x5c3820, True), p.wood(272, 102, 3, 19, 0x5c3820, True), p.fill(p.rect(250, 91, 7, 7), 0xd8d8e0), p.fill(p.rect(260, 95, 14, 3), 0xe8d8a8), tablelamp(p, 272, 98, 0x2c6c4c)
    p.front(p.rect(246, 80, 34, 41) & ((YY > 97) | (XX > 264) | ((XX < 258) & (YY > 90))) & ((YY < 102) | (XX < 252) | (XX > 271)), 120)
    # brass posts, red rope
    for x in (96, 118):
        p.shadow(x, 124, 7, 2), p.fill(p.rect(x - 1, 102, 3, 21), 0xd8a848), p.fill(p.oval(x + .5, 101, 2.5, 2.5), 0xf8d878), p.fill(p.oval(x + .5, 123, 5, 1.8), 0xb08030)
    for k in range(20):
        p.fill(p.rect(98 + k, 105 + int(6 * math.sin(k * math.pi / 20)), 2, 2), 0xb02c38)
    p.front(p.rect(92, 98, 32, 27) & ((np.abs(XX - 96) < 3) | (np.abs(XX - 118) < 3) | (YY < 114) & (p.px[..., 0] > p.px[..., 2] * 1.8)), 124)
    door(p, 4, 26, 16, 88, 0x5c3828)
    for x in (58, 252):
        sconce(p, x, 34)
    p.lamp(155, 14, 200, 0xfff0d0, 1.0), p.lamp(272, 84, 60, 0xffd8a0, .7), p.shine(155, 40, 60, 0xb0c8e8, .18)
    return p


def aerodrome():
    """Croydon, and a machine with two wings and an opinion."""
    p = Pic(0x54608c)
    p.ramp(p.rect(0, 0, W, 90), 0x0c1430, 0x54607c)
    r = np.random.RandomState(12)
    for i in range(60):
        p.dot(r.randint(W), r.randint(60), (0x8c98c0, 0xd0d8f0)[r.randint(2)])
    p.fill(p.rect(0, 88, W, 56), 0x3c5438, .1, CLOUD, .4), p.mul(p.rect(0, 88, W, 56) & ((XX * 7 + YY * 13) % 11 == 0), 1.25), p.fill(p.rect(0, 85, W, 4), 0x1c2830)
    # the shed
    p.fill(p.poly((0, 40), (46, 28), (92, 42), (92, 96), (0, 96)), 0x5c6470), p.mul(p.poly((0, 40), (46, 28), (92, 42), (92, 96), (0, 96)) & (XX % 6 == 0), .75), p.fill(p.poly((0, 36), (46, 24), (96, 40), (96, 44), (46, 29), (0, 41)), 0x343c48), p.ramp(p.rect(10, 52, 62, 44), 0xb88c50, 0x6c4c30), p.mul(p.rect(40, 52, 1, 44), .5), tiny(p, 24, 44, "CROYDON", 0xf0e8c0)
    p.wood(14, 80, 22, 4, 0x4c3424), p.fill(p.rect(18, 72, 5, 8), 0xb03c30), p.fill(p.rect(26, 74, 6, 6), 0x5c7c9c)
    # the tower with its lamp
    p.fill(p.poly((272, 90), (277, 34), (299, 34), (304, 90)), 0xc0bcb0), p.mul(p.rect(289, 34, 16, 56), .7), p.box(268, 20, 40, 15, 0x6c7888, 1.4), p.fill(p.rect(271, 23, 34, 8), 0xffe0a0), p.box(265, 16, 46, 5, 0x3c4450), p.fill(p.rect(287, 4, 2, 12), 0x3c4450), p.fill(p.oval(288, 5, 3, 3), 0xff5040), p.shine(288, 5, 20, 0xff4030, .5)
    for x in range(279, 305, 8):
        p.vline(x, 23, 8, 0x3c4450)
    p.vline(250, 46, 46, 0xc8c8d0), p.fill(p.poly((250, 46), (250, 54), (232, 58), (232, 55)), 0xf08040), p.fill(p.poly((244, 47), (244, 56), (238, 57), (238, 50)), 0xf8f0e0)
    # the machine
    p.shadow(166, 124, 78, 7)
    R, D, C2 = 0xc83838, 0x801c24, 0xf0e4c8
    p.fill(p.poly((104, 90), (216, 80), (236, 86), (236, 98), (218, 108), (180, 112), (108, 98)), R), p.mul(p.poly((108, 97), (180, 108), (218, 104), (236, 95), (236, 98), (218, 108), (180, 112)), .62), p.line(110, 92, 214, 83, 0xf08070)
    p.fill(p.poly((94, 66), (108, 68), (114, 90), (96, 92)), R), p.fill(p.poly((94, 66), (100, 67), (103, 91), (96, 92)), C2), p.fill(p.poly((88, 90), (116, 88), (118, 93), (90, 96)), D)
    p.fill(p.poly((230, 82), (240, 84), (243, 92), (240, 99), (230, 100)), 0x8c949c), p.mul(p.rect(230, 82, 14, 5), 1.4), p.fill(p.oval(243, 91, 2.6, 3.4), 0xe0b050)
    p.fill(p.poly((134, 52), (226, 48), (232, 54), (140, 59)), C2), p.mul(p.poly((136, 57), (232, 52), (232, 54), (140, 59)), .55), p.fill(p.poly((130, 102), (222, 98), (230, 104), (136, 109)), C2), p.mul(p.poly((132, 107), (230, 102), (230, 104), (136, 109)), .55)
    for x in (146, 162, 204, 220):
        p.line(x, 57, x + 2, 101, 0x7c5434, 2)
    for q in ((146, 57, 164, 101), (162, 57, 148, 101), (204, 55, 222, 100), (220, 55, 206, 100)):
        p.line(*q, 0x9ca4b4)
    p.fill(p.oval(182, 82, 7, 4), 0x201418), p.fill(p.poly((189, 80), (193, 74), (195, 80)), 0xa8d0e0), p.fill(p.oval(158, 85, 6, 3.4), 0x201418), tiny(p, 118, 90, "KIT", C2)
    p.line(196, 106, 190, 118, 0x4c4c54, 2), p.line(206, 106, 214, 118, 0x4c4c54, 2)
    for x in (190, 214):
        p.fill(p.oval(x, 118, 7, 7), 0x18181c), p.fill(p.oval(x, 118, 3, 3), 0xc0c4cc)
    p.line(104, 98, 100, 108, 0x7c5434, 2)
    p.front((p.poly((104, 88), (232, 80), (246, 86), (246, 100), (222, 126), (184, 126), (100, 110)) & (YY > 78)), 122)
    # flares along the grass, a drum of spirit
    for x in (22, 78, 262, 308):
        p.fill(p.poly((x - 3, 134), (x + 3, 134), (x + 2, 138), (x - 2, 138)), 0x3c3c40), p.fill(p.poly((x - 2, 134), (x, 127), (x + 2, 134)), 0xffc850), p.shine(x, 131, 20, 0xff9030, .6), p.lamp(x, 131, 60, 0xffa850, .8)
    p.shadow(48, 118, 12, 3), p.box(40, 98, 17, 20, 0x3c6c54, 1.5), p.hline(40, 104, 17, 0x28483c), p.hline(40, 111, 17, 0x28483c), tiny(p, 41, 105, "FUEL", 0xe8e8c0), p.front(p.rect(40, 98, 17, 20), 117)
    p.lamp(56, 60, 90, 0xffd090, .9), p.lamp(190, 60, 130, 0xd0d8ff, .85), p.lamp(286, 28, 80, 0xffe0a0, .7), p.shine(286, 27, 34, 0xffd890, .35)
    return p


def clockworks():
    """The room under the bells: the Great Clock's own works."""
    p = Pic(0x54505c)
    p.fill(p.rect(0, 0, W, 98), 0x8c7c68, .08, CLOUD, .25), brickwork(p, p.rect(0, 0, W, 98), 0x8c7c68, 18, 8)
    p.fill(p.rect(0, 98, W, 46), 0x5c5048, .07, CLOUD, .3), p.mul(p.rect(0, 98, W, 46) & (((XX - 150) * 40 // np.maximum(YY - 56, 1)) % 20 == 0), .65), p.mul(p.rect(0, 98, W, 46) & ((YY == 106) | (YY == 118) | (YY == 134)), .65)
    # a round window: the river
    p.fill(p.oval(38, 30, 19, 19), 0xb0a490), p.ramp(p.oval(38, 30, 15, 15), 0x101c40, 0x5c7098), p.vline(38, 15, 30, 0x4c4840), p.hline(23, 30, 30, 0x4c4840)
    for x, y in ((29, 38), (34, 40), (43, 39), (47, 37)):
        p.dot(x, y, 0xf0c070)
    # the cupboard, padlocked
    p.shadow(34, 104, 24, 5), p.wood(14, 54, 40, 48, 0x5c4838, True), p.panel(18, 58, 15, 40, 0), p.panel(35, 58, 15, 40, 0), p.box(30, 74, 8, 8, 0xc89840, 1.5), p.fill(p.rect(32, 70, 4, 4), 0x8c8c94)
    # two iron beds, and what stands on them
    p.shadow(158, 116, 88, 8)
    p.box(74, 88, 172, 8, 0x3c5c4c, 1.6), p.box(74, 58, 172, 5, 0x3c5c4c, 1.6)
    for x in (76, 132, 188, 238):
        p.box(x, 58, 6, 56, 0x34503f, 1.6)
    p.fill(p.rect(74, 89, 172, 1), 0xe0b858), p.front(p.rect(74, 88, 172, 8) | p.rect(76, 58, 6, 56) | p.rect(132, 58, 6, 56) | p.rect(188, 58, 6, 56) | p.rect(238, 58, 6, 56), 113)
    for x, y, r, c in ((104, 60, 24, BRASS), (126, 38, 11, 0xc8c8d0), (94, 30, 9, BRASS), (160, 65, 18, 0xc89c48), (178, 42, 13, 0xb8bcc8), (214, 59, 25, BRASS), (232, 34, 10, 0xc8a050), (196, 34, 8, 0xc8c8d0)):
        gear(p, x, y, r, c)
    for x, w in ((86, 30), (148, 26), (198, 34)):     # the drums, with their ropes
        p.box(x, 78, w, 10, 0x8c6c44), p.mul(p.rect(x, 78, w, 10) & (XX % 3 == 0), .55), p.mul(p.rect(x, 79, w, 2), 1.4)
    p.front(p.rect(80, 20, 162, 68) & ((np.hypot(XX - 104, YY - 60) < 25) | (np.hypot(XX - 160, YY - 65) < 20) | (np.hypot(XX - 214, YY - 59) < 26)), 113)
    # the striker's fly on its shaft; the pendulum's rod going down, with pennies on it
    p.fill(p.rect(212, 6, 3, 32), 0x8c949c), p.fill(p.poly((190, 10), (212, 6), (212, 16), (190, 20)), 0x6c7884), p.fill(p.poly((215, 6), (238, 10), (238, 20), (215, 16)), 0x7c8894)
    p.fill(p.poly((148, 118), (178, 118), (184, 132), (142, 132)), 0x18141c), p.line(148, 118, 178, 118, 0xb08c40)
    # the way up
    for k in range(9):
        p.box(258 + k * 6, 96 - k * 9, 34, 4, 0x3c4450, 1.7), p.fill(p.rect(258 + k * 6, 100 - k * 9, 34, 5), 0x20242c)
    p.line(262, 78, 318, -6, 0xc8a050, 2)
    for k in range(6):
        p.vline(266 + k * 9, 72 - k * 13, 24, 0x7c848c)
    for x in (66, 168, 250):
        p.vline(x, 0, 6, 0x201c20), p.fill(p.poly((x - 7, 10), (x - 3, 5), (x + 3, 5), (x + 7, 10)), 0x3c6050), p.fill(p.oval(x, 11, 3.6, 2), 0xfff0b0), p.shine(x, 11, 26, 0xffd080, .4), p.lamp(x, 11, 130, 0xffe0a8, .85)
    return p


def behind():
    """Behind the face: everything the other way round, and very bright."""
    p = Pic(0x4c4850)
    p.fill(p.rect(0, 0, W, 144), 0x3c3840, .08, CLOUD, .3)
    cx, cy, R = 176, 58, 78
    d, a = np.hypot(XX + .5 - cx, YY + .5 - cy), np.arctan2(YY + .5 - cy, XX + .5 - cx)
    up = YY < 112
    p.fill((d < R + 7) & up, 0x24242c), p.mul((d < R + 7) & (d > R + 4) & up, 1.7)
    disc = (d < R) & up
    p.fill(disc, 0xf8ecc0, .03, noise(5, 7, cellx=9), .16)
    ink = 0x343c50
    for q in (R - 1.5, R * .82, R * .60, R * .3):
        p.fill(disc & (np.abs(d - q) < 1.2), ink)
    p.fill(disc & (np.abs(((a * 30 / np.pi) % 1) - .5) < .045 * 60 / np.maximum(d, 20)) & (d > R * .3), ink)
    p.fill(disc & (d > R * .82) & (np.abs(((a * 30 / np.pi) % 1) - .5) < .1), ink)
    for k in range(12):             # the hours, backwards
        t = -math.pi / 2 - k * math.pi / 6
        n = "XII I II III IV V VI VII VIII IX X XI".split()[k][::-1]
        x, y, w = cx + R * .71 * math.cos(t), cy + R * .71 * math.sin(t), 4 * len(n)
        p.fill(disc & p.rect(int(x - w / 2) - 1, int(y) - 4, w + 1, 9), 0xfff4d0)
        for i, ch in enumerate(n):
            u = int(x - w / 2) + i * 4
            if ch == "I":
                p.vline(u + 1, int(y) - 3, 7, 0x202840)
            elif ch == "X":
                p.line(u, int(y) - 3, u + 3, int(y) + 3, 0x202840), p.line(u + 3, int(y) - 3, u, int(y) + 3, 0x202840)
            else:
                p.line(u, int(y) - 3, u + 1, int(y) + 3, 0x202840), p.line(u + 3, int(y) - 3, u + 1, int(y) + 3, 0x202840)
    # the hands' shadows: five to nine, from the wrong side
    for t, ln, w in ((math.radians(27.5 + 240), 40, 6), (math.radians(330), 68, 4)):
        x, y = cx - ln * math.sin(t), cy - ln * math.cos(t)
        p.line(cx, cy, x, y, 0x50586c, w), p.line(cx, cy, cx + (cx - x) * .2, cy + (cy - y) * .2, 0x50586c, w + 2)
    p.fill(p.oval(cx, cy, 6, 6), 0x3c4458)
    # what turns them
    p.box(cx - 4, cy - 4, 9, 9, BRASS), gear(p, cx, cy, 9, 0xc89c48), p.line(cx, cy, 96, 104, 0x5c5c64, 3), gear(p, 96, 100, 12, BRASS), p.box(84, 110, 26, 6, 0x34503f, 1.6), p.front(p.rect(82, 86, 30, 30) & ((np.hypot(XX - 96, YY - 100) < 14) | (YY > 109)), 115)
    # the gallery, its rail, the lamps
    p.fill(p.rect(0, 108, W, 36), 0x4c4c58, .06, CLOUD, .2), p.mul(p.rect(0, 108, W, 36) & ((XX % 5 == 0) | (YY % 4 == 0)), .72), p.fill(p.rect(0, 107, W, 2), 0x8c94a0)
    p.fill(p.rect(0, 141, W, 3), 0x20242c)
    for x in range(0, 60, 14):      # an iron stair to the works
        p.box(x - 4, 84 + x // 2, 16, 3, 0x5c6470, 1.6)
    p.wood(6, 40, 34, 68, 0x4c4038, True), p.box(10, 46, 26, 58, 0x18181c)
    for y in range(8, 104, 24):     # a bank of lamps at each side
        p.fill(p.oval(292, y, 5, 5), 0xfff8d8), p.shine(292, y, 20, 0xffe8a0, .7)
    p.box(290, 0, 4, 108, 0x34343c)
    p.lamp(cx, cy, 190, 0xfff0c8, 1.35, power=1.2), p.shine(cx, cy, 90, 0xffe8b0, .16), p.lamp(292, 56, 90, 0xffe8b0, .8), p.lamp(60, 120, 90, 0x8090c0, .5)
    return p


PLACES5 = [(146, 6, "flat"), (106, 40, "club"), (116, 102, "lab"), (40, 38, "theatre"), (72, 74, "tube"), (238, 30, "works"), (200, 58, "bank"), (150, 74, "tower"), (262, 112, "aerodrome")]


def london5():
    return london(PLACES5)


def pin5(p, x, y, what, b, roof, win, ink):
    if what == "theatre":
        b(5, 4, 24, 18, 0xd8c8a0), p.fill(p.poly((x + 4, y + 5), (x + 17, y - 5), (x + 30, y + 5)), ink), p.fill(p.poly((x + 7, y + 4), (x + 17, y - 3), (x + 27, y + 4)), 0xc83848), p.fill(p.rect(x + 8, y + 8, 18, 5), 0xf8e080)
        for a in (8, 13, 19, 24):
            p.fill(p.rect(x + a, y + 14, 2, 8), 0xf8f0d8)
    elif what == "tube":
        b(6, 6, 22, 16, 0x9c3434), p.fill(p.rect(x + 11, y + 11, 12, 11) | p.oval(x + 17, y + 11, 6, 4), 0x18141c), p.fill(p.poly((x + 17, y - 5), (x + 23, y + 1), (x + 17, y + 7), (x + 11, y + 1)), ink), p.fill(p.poly((x + 17, y - 3), (x + 21, y + 1), (x + 17, y + 5), (x + 13, y + 1)), 0xf8f0e0), p.hline(x + 11, y + 1, 13, 0x2c4c8c)
    elif what == "works":
        b(4, 9, 26, 13, 0x8c5444), p.fill(p.rect(x + 24, y - 7, 5, 16), ink), p.fill(p.rect(x + 25, y - 6, 3, 15), 0xb87058), win((8, 14), (13, 14), (18, 14))
        for a in (4, 11, 18):
            p.fill(p.poly((x + a, y + 9), (x + a, y + 2), (x + a + 7, y + 9)), 0x5c646c)
    elif what == "bank":
        b(4, 7, 26, 15, 0xd8d0bc), p.fill(p.poly((x + 2, y + 7), (x + 17, y - 2), (x + 32, y + 7)), ink), p.fill(p.poly((x + 5, y + 6), (x + 17, y - 1), (x + 29, y + 6)), 0xe8e0d0)
        for a in (6, 11, 21, 26):
            p.vline(x + a, y + 8, 14, 0x9c9080), p.vline(x + a + 1, y + 8, 14, 0xf8f4e8)
        p.fill(p.oval(x + 17, y + 16, 3.5, 3.5), 0x8c98a8)
    elif what == "tower":
        b(12, 0, 10, 22, 0xc8ac78), p.fill(p.poly((x + 10, y), (x + 17, y - 12), (x + 24, y)), ink), p.fill(p.poly((x + 12, y - 1), (x + 17, y - 10), (x + 22, y - 1)), 0x4c6458), p.fill(p.oval(x + 17, y + 6, 4, 4), 0xfff4c8), p.vline(x + 17, y + 3, 3, ink), p.hline(x + 15, y + 6, 2, ink), b(22, 14, 9, 8, 0xc8ac78), b(3, 14, 9, 8, 0xc8ac78)
    elif what == "aerodrome":
        p.fill(p.oval(x + 17, y + 18, 18, 7), 0x6c9458), p.fill(p.rect(x + 4, y + 8, 27, 3), ink), p.fill(p.rect(x + 5, y + 8, 25, 2), 0xf0e4c8), p.fill(p.poly((x + 2, y + 14), (x + 30, y + 11), (x + 31, y + 16), (x + 4, y + 16)), 0xc83838), p.fill(p.rect(x + 6, y + 18, 24, 2), 0xf0e4c8), p.line(x + 10, y + 10, x + 10, y + 18, ink), p.line(x + 26, y + 10, x + 26, y + 18, ink), p.fill(p.poly((x + 1, y + 8), (x + 5, y + 14), (x + 1, y + 15)), 0xc83838)
