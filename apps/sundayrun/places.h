#pragma once
/* Where the run goes (original code): each place laid out, and its hours. */
static const struct hour *hour_a, *hour_b;
static struct hour hour_at(int32_t pos)
{
    int t = (int)((int64_t)pos * 256 / MAX(1, (segs - AHEAD) * SEG));
    return between(hour_a, hour_b, MIN(256, MAX(0, t)));
}
static void others(int n)
{
    static const int16_t pics[3] = { P_BLUE0, P_GREEN0, P_VAN0 };
    ncars = n;
    for (int i = 0; i < n; i++)
        cars[i] = (struct car){ (60 + i * (900 / n) + roll(20)) * SEG, 0, pics[roll(3)], (int16_t)(120 + roll(60)), 0, 0, (uint8_t)roll(3), 0, 0 }, cars[i].x = (int16_t)((cars[i].lane - 1) * HALF * 2 / 3);
}
/* The coast road, late on a Sunday: the sea on the right, and villages */
static void coast(void)
{
    clean_road(G_GRASS, G_SEA);
    lay(200, 0, 0);
    put_thing(36, 0, P_START, false, 0, false);
    row(10, 190, 30, -345, P_WALL, false, 0, true);
    village(50, 5);
    int a = segs;
    lay(160, 20, 900), lay(160, -34, -1500), lay(120, 0, 2600);
    sharp(a + 180, a + 320, -34);
    lay(140, 30, -2300), lay(180, 12, 0);
    put_thing(segs - 60, -700, P_LIGHTHOUSE, false, 2, true);
    a = segs;
    lay(220, -26, 1800), lay(160, 0, -2600), lay(120, 42, 800);
    sharp(a + 380, a + 500, 42);
    a = segs;
    lay(180, 0, 0);
    village(a, 6);
    lay(200, -38, 3000), lay(90, 0, 1200), lay(150, 24, -4200);
    put_thing(segs - 150, 420, P_PHONE, false, 1, true);
    lay(260, -20, 0), lay(220, 36, 2400), lay(200, 0, -2400);
    put_thing(segs - 90, -760, P_LIGHTHOUSE, true, 2, true);
    lay(420, 0, 0);
    PEOPLE(210, segs, shore);
    row(200, segs, 34, -395, P_POLE, false, 0, true);
    for (int at = 60; at < segs; at += 90 + roll(80))      /* boats, out on the water */
        put_thing(at, 900 + roll(1700), roll(2) ? P_BOAT : P_BOAT2, roll(2), 1, false);
    settle();
    hour_a = &GOLDEN, hour_b = &SUNSET;
    others(14);
}
static void neon(void)
{
    clean_road(G_CITY, G_CITY);
    lay(200, 0, 0), lay(160, 26, 800), lay(200, -32, -800), lay(200, 0, 2200), lay(200, 30, -2200), lay(200, -24, 0), lay(260, 0, 1500), lay(200, 40, -1500), lay(420, 0, 0);
    PEOPLE(4, segs, town);
    row(12, segs, 40, -320, P_LAMPPOST, true, 2, true);
    row(32, segs, 40, 320, P_LAMPPOST, false, 2, true);
    settle();
    hour_a = &NEON, hour_b = &NEON;
    others(14);
}
static void lane(void)
{
    clean_road(G_GRASS, G_GRASS);
    lay(160, 0, 0), lay(160, 24, 1800), lay(160, -36, -1800), lay(100, 0, 2600), lay(120, 0, -3400), lay(200, 32, 0), lay(200, -28, 2500), lay(200, 0, -1700), lay(420, 0, 0);
    put_thing(36, 0, P_START, false, 0, false);
    PEOPLE(4, segs, lanes);
    village(50, 4);
    settle();
    hour_a = &AFTERNOON, hour_b = &GOLDEN;
    others(14);
}
static void storm(void)
{
    clean_road(G_MOOR, G_MOOR);
    lay(160, 0, 0), lay(160, 24, 1800), lay(160, -36, -1800), lay(100, 0, 2600), lay(120, 0, -3400), lay(200, 32, 0), lay(200, -28, 2500), lay(200, 0, -1700), lay(420, 0, 0);
    PEOPLE(4, segs, moor);
    settle();
    hour_a = &STORM, hour_b = &NIGHT;
    others(12);
}
static void place(int n)
{
    dice = 1984 + (uint32_t)n;
    (n == 0 ? coast : n == 1 ? neon : n == 2 ? lane : storm)();
    me.y = road_y(CARZ), me.lean = me.y + EYE, me.hor = 116 * 16, me.gear = 1;
}
