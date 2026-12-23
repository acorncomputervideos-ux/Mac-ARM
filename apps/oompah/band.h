#pragma once
/*
 * The band (original pixel art): five players, 26 dots by 38, each on a
 * bit of stage with whatever they play. The pictures are letters, a dot
 * each; band_dot says what colour. tests/host/test_oompah.c draws them all.
 */
enum { BAND_W = 26, BAND_H = 38 };
enum { P_KEYS, P_GUITAR, P_FLUTE, P_BELL, P_FIDDLE, P_TRUMPET, P_TUBA, P_DRUM };
static uint32_t band_px[BAND_H][BAND_W];
static struct { uint32_t coat, skin, hair; } band_who;

static uint32_t band_mix(uint32_t a, uint32_t b, int t)          /* t of 256 */
{
    uint32_t c = 0;
    for (int s = 0; s < 24; s += 8)
        c |= (uint32_t)(((int)(a >> s & 255) * (256 - t) + (int)(b >> s & 255) * t) >> 8) << s;
    return c;
}
static uint32_t band_dot(char c)
{
    uint32_t coat = band_who.coat, skin = band_who.skin, hair = band_who.hair;
    switch (c) {
    case 'o': return 0x1e1426;
    case 'k': return band_mix(coat, 0xfff0d0, 110);
    case 'c': return coat;
    case 'C': return band_mix(coat, 0x201040, 90);
    case 'K': return band_mix(coat, 0x140a30, 150);
    case 'h': return band_mix(skin, 0xfff4e0, 110);
    case 's': return skin;
    case 'S': return band_mix(skin, 0x6a2838, 80);
    case 'p': return band_mix(skin, 0xe84858, 100);
    case 'r': return hair;
    case 'R': return band_mix(hair, 0x180c20, 110);
    case 'q': return band_mix(hair, 0xffffff, 80);
    case 'y': return 0xfff2a0;
    case 'g': return 0xf0b830;
    case 'G': return 0xb06a18;
    case 'D': return 0x6a3410;
    case 'w': return 0xfdf8ec;
    case 'W': return 0xb8b0c0;
    case 'b': return 0x3a3048;
    case 'e': return 0x1e1426;
    case 'm': return 0x701c2c;
    case 'n': return 0xc87834;
    case 'N': return 0x84421c;
    case 'l': return 0xeca860;
    case 't': return 0x4a5088;
    case 'T': return 0x2c2e58;
    case 'x': return 0xd04040;
    case 'X': return 0x8a2438;
    default: return 0;
    }
}
static void band_put(const char *const *rows, int n, int x, int y)
{
    for (int j = 0; j < n; j++)
        for (int i = 0; rows[j][i]; i++)
            if (rows[j][i] != '.' && x + i >= 0 && x + i < BAND_W && y + j >= 0 && y + j < BAND_H)
                band_px[y + j][x + i] = band_dot(rows[j][i]);
}
#define BAND(a, x, y) band_put(a, (int)(sizeof(a) / sizeof *(a)), x, y)

static const char *const band_body[] = {
    "....oooooooooo....",
    "..ooygkcwwcCgGoo..",
    ".okkygkcwwcCgGCKo.",
    ".okcccckccCcccCKo.",
    "okccocckggCccoCCKo",
    "okcCocckccCccoCCKo",
    "okcCocckggCccoCCKo",
    "okcCocckccCccoCCKo",
    ".okcCockggCccoCKo.",
    ".owwwockccCccowWo.",
    "..ooooDDygDDDooo..",
    "....okcccccCCKo...",
    "....ottttoTTTTo...",
    "....ottto.oTTTo...",
    "....ottto.oTTTo...",
    "...obbbbo.obbbbo..",
    "...oooooo.oooooo..",
};
static const char *const band_head[] = {
    "......oo......",
    "....ooxxoo....",
    "..ookkcxccoo..",
    ".okkcccccccCo.",
    ".okccccccccCo.",
    ".oyyggggggGGo.",
    "ooobbbbbbbbooo",
    ".oobbbbbbbboo.",
    "oshhhssssssSSo",
    "oShwehsswesSSo",
    "oShwehsswesSSo",
    ".ohhhssSsssSo.",
    ".oppsssssppSo.",
    ".ohsssssssSSo.",
    "..osssssSSSo..",
    "...oooooooo...",
};
/* what makes each of them somebody: put over the head, two dots wider */
static const char *const band_tache[] = { "...qr.....rR....", "..qrrrr.rrrRR...", "..qr.rrrrrr.RR.." };
static const char *const band_locks[] = {
    "ooo..........ooo", "oqro........orRo", "oqro........orRo", "oqro........orRo", "oqro........orRo", "oqrro......orrRo", "oqrro......orrRo", ".oqrro....orrRo.", "..ooo......ooo..",
};
static const char *const band_glasses[] = { "...gggg..gggg..", "..ggWeggggWegg.", "...gweg..gweg..", "...GggG..GggG.." };
static const char *const band_beard[] = { "..oqqrrrrrrrRo..", "..oqrrrrrrrRRo..", "..oqrrrmmrrrRo..", "...oqrrrrrrRo...", "....orrrrRRo....", ".....oorroo....." };
static const char *const band_mop[] = { ".oqro......orRo.", "oqrro......orrRo", "oqro........orRo", ".oo..........oo." };

static const char *const band_guitar[] = {
    "..................ooo.", ".................oNnNo", "................oNnNo.", "..............ooNNoo..", "............oowNNo....", "..........oowNNoo.....",
    "...ooooooowNNoo.......", "..olnnnnxNNoo.........", ".olnnnnooNNno.........", ".olnnnooobnnNo........", ".olnnnobbonnNo........", ".onnnnnooWnnNo........",
    ".onnnnnnnnnNNo........", "..oNnnnNNNNNo.........", "...ooooooooo..........",
};
static const char *const band_keys[] = {
    "oooooooooooooooooooooooo", "oxxxggcoyoyokkkkkkkkkcCo", "oKKKKKKKKKKKKKKKKKKKKKKo", "owwowowwowowowwowowwowWo", "owwowowwowowowwowowwowWo", "owwwwwwwwwwwwwwwwwwwwwWo", "oWWWWWWWWWWWWWWWWWWWWWWo", "oooooooooooooooooooooooo",
};
static const char *const band_flute[] = { "oooooooooooooooo", "owwWwwoWwoWwoWwo", "oWWbWWoWWoWWoWWo", "oooooooooooooooo" };
static const char *const band_bell[] = {
    "....oo....", "...oNNo...", "...onno...", "...onno...", "...oGGo...", "..oyggGo..", "..oyggGo..", ".oyyggGGo.", ".oyyggGGo.", "oyyyggggGo", "oGGGGGGGDo", ".ooogGooo.", "....oo....",
};
static const char *const band_fiddle[] = {
    "...ooooo............", "..olnnnNo...........", ".olnnnnnNo..........", ".onnnonnNooooooooooo", "..onnonbbbbbbbbNNNGo", ".onnnonnNooooooooooo", ".olnnnnnNo..........", "..oNnnNNo...........", "...ooooo............",
};
static const char *const band_bow[] = { "..............oo", "............ooWo", "..........ooWoo.", "........ooWoo...", "......ooWoo.....", "....ooWoo.......", "..ooWoo.........", ".oNoo...........", ".oo............." };
static const char *const band_trumpet[] = {
    "....ooooooo....", "..ooyyyggggoo..", ".oyyggGGGgggGo.", ".oygGDDDDDGgGo.", "oyggDooooooGgGo", "oygGDoobbooDgGo", "oygGDobbbooDgGo", "oygGDooooooDgGo", "oyggDoooooDGgGo", ".oggGDDDDDGgGo.", ".oGgggGGGggGGo.", "..ooGGGGGGGoo..", "....ooooooo....",
};
static const char *const band_tuba[] = {
    "..oooooooooooo....", "ooyyyggggggggGoo..", "oyGDDDDDDDDDDGGo..", "oogGGGGGGGGGGGoo..", "..oygggggggGGo....", "...oygggggGGo.....", "....oyggggGo......", "....oyggGGo.oooo..",
    "....oyggGoooyggGo.", "....oyggGogGoooGGo", "....oyggGoWoWoWoGo", "....oyggGoWoWoWoGo", "....oyggGogogogoGo", "....oyggGoooooooGo", "....oyggGGo..ogGGo", ".....oyggGGooggGo.", "......oyggggggGo..", ".......oooooooo...",
};
static const char *const band_drum[] = {
    "...oooooooooooooooo...", ".oowwwwwwwwwwwwwwWWoo.", "owwwwwwwwwwwwwwwwwWWWo", "oGoowwwwwwwwwwwwWWooDo", "oygGooooooooooooooGgDo", "oxwxxygxxxwxxxygxXXwXo", "oxxwygxwxwxwxygxwXwXXo", "oxxxwxxxwxxxwxxxwXXXXo",
    "oxxygwxygxwxygwxygXXXo", "oxygxxwxxwxwxxwxxygXXo", "oygGGGGGGGGGGGGGGGGgDo", ".oogggggggggggggGGDoo.", "...oooooooooooooooo...",
};
static const char *const band_stick[] = { "oo........", "olooo.....", ".oollooo..", "...oolnnoo", ".....oonno", ".......oo." };
static const char *const band_hand[] = { ".oooo.", "ohhsso", "ohsSSo", ".oooo." };
static const char *const band_glove[] = { ".oooo.", "owwwWo", "owWWWo", ".oooo." };

static int band_prop(int inst)          /* sy_insts' order */
{
    static const uint8_t of[] = { P_KEYS, P_KEYS, P_GUITAR, P_KEYS, P_KEYS, P_GUITAR, P_FLUTE, P_BELL, P_FIDDLE, P_KEYS, P_KEYS, P_TRUMPET, P_TUBA, P_BELL };
    return inst < 0 ? P_DRUM : of[inst % (int)sizeof of];
}
static void band_mirror(const char *const *rows, int n, int w, int x, int y)
{
    for (int j = 0; j < n; j++)
        for (int i = 0; i < w && rows[j][i]; i++) {
            int at = x + w - 1 - i;
            if (rows[j][i] != '.' && at >= 0 && at < BAND_W && y + j >= 0 && y + j < BAND_H)
                band_px[y + j][at] = band_dot(rows[j][i]);
        }
}
/* Player k (4: the drummer) with instrument `inst` (-1: drums), this loud
 * (0 to 100) at this moment (60ths of a second), into band_px. */
static void band_paint(int k, int inst, uint32_t coat, int loud, uint32_t now)
{
    static const uint32_t skins[5] = { 0xf0b890, 0xb87850, 0xf8d0b0, 0x8a5238, 0xe0a070 }, hairs[5] = { 0xc85820, 0x3c2438, 0xe8c050, 0xa8a4b0, 0x6a3c20 };
    int prop = band_prop(inst), on = loud > 12, beat = on ? (int)(now / 9 + (uint32_t)k) & 1 : 0, hit = loud > 45;
    int hy = beat ? 1 : 0, sway = on ? ((int)(now / 18 + (uint32_t)k) & 3) : 1;
    sway = sway == 3 ? 1 : sway;                /* 0 1 2 1 */
    band_who.coat = coat, band_who.skin = skins[k], band_who.hair = hairs[k];
    /* the stage: curtains in folds, a lamp's light when playing, boards */
    uint32_t cloth = band_mix(coat, 0x180c30, 170), lit = band_mix(coat, 0xffe8b0, 90);
    for (int y = 0; y < BAND_H; y++)
        for (int x = 0; x < BAND_W; x++) {
            static const uint8_t fold[6] = { 90, 40, 0, 0, 50, 110 };
            uint32_t c = band_mix(cloth, 0x0c0618, fold[x % 6]);
            if (y < 3)
                c = y == 2 ? 0xb06a18 : (x + y) % 6 < 3 ? band_mix(coat, 0x140a30, 60) : band_mix(coat, 0x140a30, 110);
            else if (y > 32)
                c = y == 33 ? 0xd89858 : (x + (y & 1) * 5) % 9 == 0 ? 0x6a3818 : y & 1 ? 0xa86838 : 0x945830;
            else if (on) {              /* the light: a cone, its edge in chequers */
                int d = (x > 12 ? x - 12 : 12 - x) * 3 - y;
                if (d < -3 || (d < 3 && (x + y) % 2))
                    c = band_mix(c, lit, 110);
            }
            if (y > 34 && (x < 24 && x > 2) && (y == 35) && (x + y) % 2)
                c = 0x5a3014;           /* a shadow under the feet */
            band_px[y][x] = c;
        }
    if (prop == P_TUBA)
        BAND(band_tuba, 0, hit ? 5 : 6);
    if (k == 1)
        BAND(band_locks, 5, 11 + hy);
    BAND(band_body, 4, 19);
    int hx = 6 + (prop == P_TUBA ? 4 : 0), top = 5 + hy;
    if (k == 4)
        BAND(band_mop, hx - 1, top + 6);
    BAND(band_head, hx, top);
    if (k == 0 && prop != P_TUBA)
        BAND(band_tache, hx - 1, top + 11);
    if (k == 2)
        BAND(band_glasses, hx - 1, top + 8);
    if (k == 3)
        BAND(band_beard, hx - 1, top + 11);
    bool blow = prop == P_TUBA || prop == P_TRUMPET || prop == P_FLUTE;
    if ((!blow && hit) || (now + (uint32_t)k * 70) % 260 < 8) {         /* lost in the music; or a blink */
        uint32_t lid = band_dot('S');
        for (int i = 0; i < 2; i++) {
            int x = hx + (i ? 8 : 3), y = top + 9;
            if (k == 2)
                continue;
            band_px[y][x] = band_px[y][x + 1] = band_dot('s');
            band_px[y + 1][x] = band_px[y + 1][x + 1] = lid;
            band_px[y + 1][x] = band_dot('e'), band_px[y + 1][x + 1] = band_dot('e');
        }
    }
    if (!blow && k != 3) {              /* singing along */
        int y = top + 13;
        for (int x = hx + 5; x < hx + 9; x++)
            band_px[y][x] = band_dot(on ? 'm' : x == hx + 5 ? 's' : 'S');
        if (hit)
            band_px[y + 1][hx + 6] = band_px[y + 1][hx + 7] = band_dot('x');
    }
    if (blow && on) {                   /* cheeks */
        int r = hit ? 2 : 1;
        for (int side = 0; side < 2; side++)
            for (int j = -r; j <= r; j++)
                for (int i = -r; i <= r; i++)
                    if (i * i + j * j <= r * r + 1)
                        band_px[top + 12 + j][(side ? hx + 11 : hx + 2) + i] = band_dot(i * i + j * j > r * r - 1 && j > 0 ? 'S' : i + j < -1 ? 'h' : 'p');
    }
    switch (prop) {
    case P_TUBA:
        BAND(band_glove, 9, 28);
        break;
    case P_TRUMPET:
        BAND(band_trumpet, 6, 18 + (hit ? -1 : 0) + hy);
        BAND(band_glove, 3, 25 + hy), BAND(band_glove, 17, 25 + hy);
        break;
    case P_FLUTE:
        BAND(band_flute, 10, 17 + hy);
        BAND(band_glove, 13 + (beat ? 1 : 0), 19 + hy), BAND(band_glove, 19, 19 + hy);
        break;
    case P_GUITAR:
        BAND(band_guitar, 3, 17);
        BAND(band_glove, 8, 25 + beat * 2), BAND(band_glove, 18 - beat, 19);
        break;
    case P_KEYS:
        BAND(band_keys, 1, 27);
        BAND(band_glove, 4 + sway, 25 - (beat ? 1 : 0)), BAND(band_glove, 16 - sway, 24 + (beat ? 1 : 0));
        break;
    case P_BELL:
        BAND(band_bell, 0, 18 + (on ? (sway - 1) * 2 : 0)), BAND(band_bell, 16, 18 - (on ? (sway - 1) * 2 : 0));
        BAND(band_glove, 2, 17 + (on ? (sway - 1) * 2 : 0)), BAND(band_glove, 18, 17 - (on ? (sway - 1) * 2 : 0));
        break;
    case P_FIDDLE:
        BAND(band_fiddle, 5, 19 + hy);
        BAND(band_bow, 3 + sway * 2, 17 + hy);
        BAND(band_glove, 1 + sway * 2, 24 + hy), BAND(band_glove, 20, 21 + hy);
        break;
    case P_DRUM:
        BAND(band_drum, 2, 25);
        BAND(band_stick, 2, on && beat ? 17 : 21), band_mirror(band_stick, 6, 10, 14, on && !beat ? 17 : 21);
        BAND(band_glove, 0, on && beat ? 15 : 19), BAND(band_glove, 20, on && !beat ? 15 : 19);
        break;
    }
    if (on)                             /* and the music itself, floating off */
        for (int i = 0; i < 2; i++) {
            int t = (int)((now / 3 + (uint32_t)(i * 15 + k * 7)) % 30), x = i ? 23 : 1, y = 19 - t / 2;
            x += (t / 5 & 1) ? 0 : i ? -1 : 1;
            if (t > 22 || loud < 25 + i * 25 || y < 4)
                continue;
            uint32_t c = t > 16 ? 0xf0b830 : 0xfff2a0;
            band_px[y][x] = band_px[y - 1][x] = c;
            if (y > 5)
                band_px[y + 1][x] = band_px[y + 1][x - 1 + (x == 0)] = c;
            band_px[y - 1][x + 1 - (x == BAND_W - 1)] = c;
        }
}
