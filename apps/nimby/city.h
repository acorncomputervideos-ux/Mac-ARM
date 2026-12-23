#pragma once
/*
 * Nimby's city (0.991; original code; docs/NIMBY.md), knowing nothing of the
 * screen: a map of 64 by 64 squares, what may be built, and a month's life
 * in sixteen steps. tests/host/test_nimby.c plays it.
 */
enum { CN = 64, C_MONTHS = 240, C_NEWS = 4 };
enum { K_GRASS, K_TREES, K_WATER, K_RUBBLE, K_FLAME, K_ROAD, K_BRIDGE, K_WIRE, K_ROADWIRE, K_HOME, K_SHOP, K_WORK, K_PARK, K_FOUNTAIN, K_POLICE, K_FIRE,
       K_SCHOOL, K_COAL, K_WIND, K_STADIUM, K_HALL, K_STATUE, KINDS };
enum { T_LOOK, T_CLEAR, T_ROAD, T_WIRE, T_HOME, T_SHOP, T_WORK, T_PARK, T_POLICE, T_FIRE, T_SCHOOL, T_COAL, T_WIND, T_STADIUM, T_HALL, T_STATUE, TOOLS };
static const struct { const char *name; int cost, kind; } c_tools[TOOLS] = {
    { "Look", 0, -1 }, { "Clear", 2, K_GRASS }, { "Road", 10, K_ROAD }, { "Power line", 5, K_WIRE }, { "Homes", 20, K_HOME }, { "Shops", 25, K_SHOP },
    { "Works", 25, K_WORK }, { "Park", 40, K_PARK }, { "Police", 500, K_POLICE }, { "Fire station", 500, K_FIRE }, { "School", 600, K_SCHOOL },
    { "Coal power", 3000, K_COAL }, { "Windmill", 450, K_WIND }, { "Stadium", 4000, K_STADIUM }, { "Town hall", 0, K_HALL }, { "Statue", 0, K_STATUE },
};
enum { TREE_COST = 1, BRIDGE_COST = 60, COAL_POWER = 700, WIND_POWER = 45 };
enum { N_NONE, N_HOMES, N_SHOPS, N_WORKS, N_POWER, N_DARK, N_ROADS, N_POLICE, N_FIRES, N_SCHOOL, N_SMOKE, N_JAMS, N_TAXES, N_STADIUM, N_FIRE, N_TWISTER, N_CAT, N_POOR,
       N_VILLAGE, N_TOWN, N_BIGTOWN, N_CITY, N_GREAT, N_METRO, N_HALL, N_STATUE, N_FIREOUT, N_TREES, N_LOAN, NEWS };
static const char *const c_news[NEWS] = {
    "", "People would like more homes.", "People want more places to shop.", "People need more places to work.", "The town needs a power station.",
    "Part of town has no electricity.", "The houses need a road.", "Crime is up. We need a police station.", "We need a fire station.",
    "Parents are asking for a school.", "The air is thick with smoke!", "The roads are jammed.", "The rates are too high!", "Everybody wants a stadium.",
    "FIRE! Fire has broken out!", "WHIRLWIND! Take cover!", "A GIANT CAT is loose in the town!", "The town is out of money.",
    "You are now a village. Hooray!", "You are now a town!", "You are a big town. The band played.", "It is official: you are a city!", "What a great city this is!",
    "You are a metropolis. Take a bow.", "You have earned a town hall!", "A statue is offered, of a certain cat.", "The fire is out.", "Some trees have come up by themselves.",
    "The loan is paid back.",
};
struct c_actor { uint8_t kind, pose, left; bool back; int16_t ticks, high; int32_t x, y, gx, gy; };     /* 1 a whirlwind, 2 a cat; where, and where to: 256ths of a square */
enum { CAT_WALK, CAT_SIT, CAT_WASH, CAT_CROUCH, CAT_LEAP, CAT_LAND, CAT_AWAY };         /* pose; `left`: ticks of it to go; `high`: dots off the ground; `back`: he faces left */
struct city {
    char name[24];
    uint32_t seed;
    int32_t money, loan, month;         /* months since January 1950 */
    uint8_t phase, tax, hard, rank, gifts, funds[4];     /* funds: of 100, for roads, police, fire, schools */
    uint8_t kind[CN][CN], lvl[CN][CN], var[CN][CN], part[CN][CN];       /* part: how far along and down in a big building: x + 4 y */
    uint8_t traffic[CN][CN], trip[CN][CN];              /* trip: did those living here get to work, lately (0 to 3) */
    int32_t past[6][C_MONTHS];          /* people, shop jobs, work jobs, money, smoke, crime */
    /* worked out again as it goes; not saved */
    uint8_t power[CN][CN], reach[CN][CN], smoke[CN][CN], value[CN][CN], crime[CN][CN], cover[3][CN][CN];
    int32_t people, shop_jobs, work_jobs, supply, need, demand[3], count[KINDS], mean_smoke, mean_crime, mean_value, jams, dark, no_road, flames;
    int32_t income, share, fuel, cost[4];    /* for a year; the county's share, coal; cost: as funds */
    int32_t happy, gripe[7];            /* smoke, crime, jams, rates, dark, no work, no school: of 100 */
    int news[C_NEWS], news_x[C_NEWS], news_y[C_NEWS], nnews;
    struct c_actor act;
    bool changed;                       /* the map: for the small one */
};

static uint32_t c_random(struct city *c)
{
    c->seed ^= c->seed << 13, c->seed ^= c->seed >> 17, c->seed ^= c->seed << 5;
    return c->seed;
}
static int c_rand(struct city *c, int n) { return (int)((c_random(c) >> 4) % (uint32_t)n); }
static bool c_in(int x, int y) { return x >= 0 && y >= 0 && x < CN && y < CN; }
static bool c_zone(int k) { return k >= K_HOME && k <= K_WORK; }
static bool c_road(int k) { return k == K_ROAD || k == K_BRIDGE || k == K_ROADWIRE; }
static bool c_wired(int k) { return k == K_WIRE || k == K_ROADWIRE || k >= K_HOME; }        /* electricity goes through it */
static bool c_burns(int k) { return k == K_TREES || (k >= K_HOME && k != K_COAL); }        /* a power station has its own hoses */
static int c_size(int k, int lvl)
{
    return k == K_COAL || k == K_STADIUM ? 3 : (k >= K_POLICE && k <= K_SCHOOL) || k == K_HALL || (c_zone(k) && lvl >= 4) ? 2 : 1;
}
static void c_tell(struct city *c, int what, int x, int y)
{
    memmove(c->news + 1, c->news, sizeof c->news - sizeof *c->news);
    memmove(c->news_x + 1, c->news_x, sizeof c->news_x - sizeof *c->news_x);
    memmove(c->news_y + 1, c->news_y, sizeof c->news_y - sizeof *c->news_y);
    c->news[0] = what, c->news_x[0] = x, c->news_y[0] = y;
    c->nnews++;
}

/* ---- the land ---- */
static int c_noise(uint32_t seed, int x, int y, int size)       /* 0 to 255, smooth, a hill every `size` squares */
{
    int v[4], fx = (x % size) * 256 / size, fy = (y % size) * 256 / size;
    for (int i = 0; i < 4; i++) {
        uint32_t h = seed ^ (uint32_t)(x / size + (i & 1)) * 0x9e3779b1u ^ (uint32_t)(y / size + (i >> 1)) * 0x85ebca77u;
        h ^= h >> 15, h *= 0x2c1b3c6du, h ^= h >> 12, h *= 0x297a2d39u, h ^= h >> 15;
        v[i] = (int)(h & 255);
    }
    fx = fx * fx / 256 * (768 - 2 * fx) / 256, fy = fy * fy / 256 * (768 - 2 * fy) / 256;
    int a = v[0] + (v[1] - v[0]) * fx / 256, b = v[2] + (v[3] - v[2]) * fx / 256;
    return a + (b - a) * fy / 256;
}
enum { L_RIVER, L_COAST, L_LAKES, L_ISLAND, LANDS };
static const char *const c_lands[LANDS] = { "River", "Coast", "Lakes", "Island" };
static void c_work_out(struct city *c);
static void c_new(struct city *c, uint32_t seed, int land, int hard)
{
    memset(c, 0, sizeof *c);
    c->seed = seed ? seed : 1;
    for (int i = 0; i < 8; i++)
        c_random(c);
    c->money = hard == 0 ? 20000 : hard == 1 ? 12000 : 7000;
    c->hard = (uint8_t)hard, c->tax = 7;
    memset(c->funds, 100, sizeof c->funds);
    int bend = c_rand(c, 1000), side = c_rand(c, 2);
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++) {
            int h = c_noise(seed, x, y, 16) / 2 + c_noise(seed + 7, x, y, 7) / 4 + c_noise(seed + 9, x, y, 3) / 8, a = side ? x : y, b = side ? y : x;
            bool wet;
            if (land == L_RIVER) {
                int mid = 12 + c_noise(seed + 3, a, bend % 900, 13) * 40 / 256, wide = 2 + c_noise(seed + 4, a, 5, 9) / 80;
                wet = ABS(b - mid) <= wide || h < 38;
            } else if (land == L_COAST) {
                wet = b < 7 + c_noise(seed + 3, a, 3, 11) * 14 / 256 || h < 34;
            } else if (land == L_LAKES) {
                wet = h < 74;
            } else {
                int dx = x * 2 - CN + 1, dy = y * 2 - CN + 1;
                wet = (dx * dx + dy * dy) / 16 + 100 - h > 262;
            }
            int t = c_noise(seed + 21, x, y, 9) + c_noise(seed + 22, x, y, 4) / 2;
            c->kind[y][x] = wet ? K_WATER : t > 215 || c_rand(c, 40) == 0 ? K_TREES : K_GRASS;
            c->var[y][x] = (uint8_t)c_rand(c, 256);
        }
    c_work_out(c);
}

/* ---- building ---- */
enum { W_OK, W_EDGE, W_WATER, W_TAKEN, W_MONEY, W_NOTHING, W_LATER, W_ONE };
static const char *const c_why[] = { "", "That is off the map.", "Not on the water.", "Something is there. Clear it first.", "There is not enough money.", "There is nothing to clear.",
                                     "Not yet: the town must grow first.", "There is one already." };
static bool c_unlocked(const struct city *c, int tool) { return tool == T_HALL ? c->gifts & 1 : tool == T_STATUE ? c->gifts & 2 : true; }
/* What it would cost with its top corner at (x, y); *why: W_OK, or why not. Nought and W_OK: it is there already. */
static int c_price(const struct city *c, int tool, int x, int y, int *why)
{
    int kind = c_tools[tool].kind, n = c_size(kind < 0 ? 0 : kind, 0), cost = c_tools[tool].cost;
    *why = W_OK;
    if (!c_unlocked(c, tool)) {
        *why = W_LATER;
        return 0;
    }
    if ((tool == T_HALL || tool == T_STATUE) && c->count[kind]) {
        *why = W_ONE;
        return 0;
    }
    for (int j = y; j < y + n; j++)
        for (int i = x; i < x + n; i++) {
            if (!c_in(i, j)) {
                *why = W_EDGE;
                return 0;
            }
            int k = c->kind[j][i];
            if (tool == T_CLEAR) {
                if (k == K_WATER || k == K_GRASS)
                    *why = W_NOTHING;
                return k == K_WATER || k == K_GRASS ? 0 : k == K_TREES || k == K_RUBBLE ? 1 : cost;
            }
            if (tool == T_ROAD) {
                if (c_road(k))
                    return 0;
                if (k == K_WATER)
                    return BRIDGE_COST;
                if (k == K_WIRE)
                    return cost;
            } else if (tool == T_WIRE) {
                if (c_wired(k))
                    return 0;
                if (k == K_ROAD)
                    return cost;
            } else if (k == kind && n == 1) {
                return 0;
            }
            if (k == K_WATER)
                *why = W_WATER;
            else if (k != K_GRASS && k != K_TREES && k != K_RUBBLE)
                *why = W_TAKEN;
            if (*why)
                return 0;
            if (k != K_GRASS)
                cost += TREE_COST;
        }
    return cost;
}
static void c_put(struct city *c, int kind, int x, int y, int lvl)      /* there is room */
{
    int n = c_size(kind, lvl), v = c_rand(c, 256);
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            c->kind[y + j][x + i] = (uint8_t)kind, c->lvl[y + j][x + i] = (uint8_t)lvl;
            c->var[y + j][x + i] = (uint8_t)v, c->part[y + j][x + i] = (uint8_t)(i + 4 * j);
            c->traffic[y + j][x + i] = 0;
        }
    c->changed = true;
}
static void c_top(const struct city *c, int *x, int *y)         /* of whatever is there */
{
    int p = c->part[*y][*x];
    *x -= p & 3, *y -= p >> 2;
}
static void c_wreck(struct city *c, int x, int y, int kind)     /* all of what is there, into rubble, flames or grass */
{
    if (!c_in(x, y) || c->kind[y][x] == K_WATER)
        return;
    if (c->kind[y][x] == K_BRIDGE)
        kind = K_WATER;
    c_top(c, &x, &y);
    int n = c_size(c->kind[y][x], c->lvl[y][x]);
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++)
            if (c_in(x + i, y + j))
                c_put(c, kind, x + i, y + j, kind == K_FLAME ? 6 + c_rand(c, 8) : 0);
}
static int c_build(struct city *c, int tool, int x, int y)      /* W_OK: done */
{
    int why, cost = c_price(c, tool, x, y, &why);
    if (why)
        return why;
    if (cost > c->money)
        return W_MONEY;
    if (!cost && tool != T_HALL && tool != T_STATUE)
        return W_OK;
    c->money -= cost;
    int k = c->kind[y][x], kind = c_tools[tool].kind;
    if (tool == T_CLEAR) {
        if (k == K_ROADWIRE)
            kind = K_ROAD;              /* a bit at a time */
        c_wreck(c, x, y, k >= K_HOME && c->lvl[y][x] ? K_RUBBLE : kind);
    } else if (tool == T_ROAD) {
        c_put(c, k == K_WATER ? K_BRIDGE : k == K_WIRE ? K_ROADWIRE : K_ROAD, x, y, 0);
    } else if (tool == T_WIRE) {
        c_put(c, k == K_ROAD ? K_ROADWIRE : K_WIRE, x, y, 0);
    } else {
        if (tool == T_PARK && c_rand(c, 4) == 0)
            kind = K_FOUNTAIN;
        c_put(c, kind, x, y, 0);
        c->count[kind]++;
    }
    return W_OK;
}

/* ---- a month's life ---- */
static uint16_t c_queue[CN * CN];
static const int8_t c_dx[4] = { 0, 1, 0, -1 }, c_dy[4] = { -1, 0, 1, 0 };
static const uint16_t c_folk[3][5] = { { 0, 8, 24, 60, 420 }, { 0, 5, 16, 45, 330 }, { 0, 8, 22, 50, 300 } }; /* living, or working, in one of each size */
static const uint8_t c_uses[5] = { 0, 1, 3, 6, 36 };
static void c_electricity(struct city *c)
{
    memset(c->power, 0, sizeof c->power);
    static uint8_t seen[CN][CN];
    memset(seen, 0, sizeof seen);
    c->supply = c->need = c->dark = 0;
    for (int y0 = 0; y0 < CN; y0++)
        for (int x0 = 0; x0 < CN; x0++) {
            if (seen[y0][x0] || c->part[y0][x0] || (c->kind[y0][x0] != K_COAL && c->kind[y0][x0] != K_WIND))
                continue;
            int head = 0, tail = 0, power = 0;          /* everything joined to it; the nearest is served first */
            c_queue[tail++] = (uint16_t)(y0 * CN + x0), seen[y0][x0] = 1;
            for (int i = 0; i < tail; i++) {
                int x = c_queue[i] % CN, y = c_queue[i] / CN, k = c->kind[y][x];
                power += c->part[y][x] ? 0 : k == K_COAL ? COAL_POWER : k == K_WIND ? WIND_POWER : 0;
                for (int d = 0; d < 4; d++) {
                    int nx = x + c_dx[d], ny = y + c_dy[d];
                    if (c_in(nx, ny) && !seen[ny][nx] && c_wired(c->kind[ny][nx]))
                        seen[ny][nx] = 1, c_queue[tail++] = (uint16_t)(ny * CN + nx);
                }
            }
            c->supply += power;
            for (; head < tail; head++) {
                int x = c_queue[head] % CN, y = c_queue[head] / CN, k = c->kind[y][x];
                int uses = c_zone(k) ? c->lvl[y][x] == 4 ? c_uses[4] / 4 : c_uses[c->lvl[y][x]] : k >= K_POLICE && k != K_COAL && k != K_WIND ? 2 : 0;
                if (uses > power)
                    continue;
                power -= uses;
                c->power[y][x] = 1;
            }
        }
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++) {
            int k = c->kind[y][x];
            c->need += c_zone(k) ? c->lvl[y][x] == 4 ? c_uses[4] / 4 : c_uses[c->lvl[y][x]] : k >= K_POLICE && k != K_COAL && k != K_WIND ? 2 : 0;
            if (c_zone(k) || (k >= K_POLICE && k != K_COAL && k != K_WIND))
                c->dark += !c->power[y][x];
        }
}
static void c_roads(struct city *c)     /* how far each square is from one: up to 3, or 9 */
{
    int head = 0, tail = 0;
    memset(c->reach, 9, sizeof c->reach);
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++)
            if (c_road(c->kind[y][x]))
                c->reach[y][x] = 0, c_queue[tail++] = (uint16_t)(y * CN + x);
    while (head < tail) {
        int x = c_queue[head] % CN, y = c_queue[head] / CN;
        head++;
        if (c->reach[y][x] >= 3)
            continue;
        for (int d = 0; d < 4; d++) {
            int nx = x + c_dx[d], ny = y + c_dy[d];
            if (c_in(nx, ny) && c->reach[ny][nx] == 9 && c->kind[ny][nx] != K_WATER)
                c->reach[ny][nx] = (uint8_t)(c->reach[y][x] + 1), c_queue[tail++] = (uint16_t)(ny * CN + nx);
        }
    }
}
/* Those at (x, y) set out along the roads for somewhere of the kind wanted; the way they go gets busier. */
static bool c_journey(struct city *c, int x0, int y0, int want, int how_many)
{
    static uint16_t from[CN * CN];
    static uint8_t far_[CN * CN];
    int head = 0, tail = 0, x = x0, y = y0;
    if (c->reach[y][x] > 3)
        return false;
    while (c->reach[y][x]) {            /* to the road */
        int d = 0;
        while (d < 4 && !(c_in(x + c_dx[d], y + c_dy[d]) && c->reach[y + c_dy[d]][x + c_dx[d]] < c->reach[y][x]))
            d++;
        if (d == 4)
            return false;
        x += c_dx[d], y += c_dy[d];
    }
    memset(from, 0xff, sizeof from);
    int start = y * CN + x;
    c_queue[tail++] = (uint16_t)start, from[start] = (uint16_t)start, far_[start] = 0;
    while (head < tail) {
        int at = c_queue[head++];
        x = at % CN, y = at / CN;
        for (int d = 0; d < 4; d++) {
            int nx = x + c_dx[d], ny = y + c_dy[d], n = ny * CN + nx;
            if (!c_in(nx, ny))
                continue;
            int k = c->kind[ny][nx];
            if (k == want && c->lvl[ny][nx] && c->power[ny][nx]) {
                for (int i = 0; i < 200; i++) {
                    c->traffic[at / CN][at % CN] = (uint8_t)MIN(c->traffic[at / CN][at % CN] + how_many, 255);
                    if (at == from[at])
                        break;
                    at = from[at];
                }
                return true;
            }
            if (c_road(k) && from[n] == 0xffff && far_[at] < 48)
                from[n] = (uint16_t)at, far_[n] = (uint8_t)(far_[at] + 1), c_queue[tail++] = (uint16_t)n;
        }
    }
    return false;
}
static void c_travel(struct city *c)
{
    c->jams = 0;
    int busy = 0;
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++) {
            c->traffic[y][x] = (uint8_t)(c->traffic[y][x] * 3 / 4);
            if (c_road(c->kind[y][x]))
                busy++, c->jams += c->traffic[y][x] > 90 ? 100 : 0;
        }
    c->jams = busy ? c->jams / busy : 0;
    for (int i = 0; i < 260; i++) {
        int x = c_rand(c, CN), y = c_rand(c, CN);
        if (c->kind[y][x] != K_HOME || !c->lvl[y][x])
            continue;
        int first = c_rand(c, 2);
        bool ok = c_journey(c, x, y, first ? K_WORK : K_SHOP, 3 + c->lvl[y][x] * 3) || c_journey(c, x, y, first ? K_SHOP : K_WORK, 3 + c->lvl[y][x] * 3);
        c->trip[y][x] = (uint8_t)(ok ? 3 : c->trip[y][x] ? c->trip[y][x] - 1 : 0);
    }
}
static int16_t c_rough[CN][CN], c_even[CN][CN];
static void c_blur(int r)               /* each square the mean of those round it; twice */
{
    for (int pass = 0; pass < 2; pass++) {
        for (int y = 0; y < CN; y++) {
            int sum = 0;
            for (int x = -r; x < CN; x++) {
                sum += x + r < CN ? c_rough[y][x + r] : 0;
                sum -= x - r - 1 >= 0 ? c_rough[y][x - r - 1] : 0;
                if (x >= 0)
                    c_even[y][x] = (int16_t)(sum / (2 * r + 1));
            }
        }
        for (int x = 0; x < CN; x++) {
            int sum = 0;
            for (int y = -r; y < CN; y++) {
                sum += y + r < CN ? c_even[y + r][x] : 0;
                sum -= y - r - 1 >= 0 ? c_even[y - r - 1][x] : 0;
                if (y >= 0)
                    c_rough[y][x] = (int16_t)(sum / (2 * r + 1));
            }
        }
    }
}
static void c_air(struct city *c)
{
    static const int16_t fumes[5] = { 0, 60, 110, 170, 230 };
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++) {
            int k = c->kind[y][x];
            c_rough[y][x] = (int16_t)(k == K_WORK ? fumes[c->lvl[y][x]] : k == K_COAL ? 520 : c_road(k) ? c->traffic[y][x] / 2 : k == K_FLAME ? 400 : k == K_TREES || k == K_PARK ? -50 : 0);
        }
    c_blur(2);
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++)
            c->smoke[y][x] = (uint8_t)MIN(MAX(c_rough[y][x], 0), 255);
}
static void c_cover(struct city *c)     /* what the stations and schools look after */
{
    static const uint8_t kinds[3] = { K_POLICE, K_FIRE, K_SCHOOL };
    memset(c->cover, 0, sizeof c->cover);
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++)
            for (int s = 0; s < 3; s++) {
                if (c->kind[y][x] != kinds[s] || c->part[y][x])
                    continue;
                int strong = 220 * c->funds[s + 1] / 100 / (c->power[y][x] ? 1 : 3) / (c->reach[y][x] <= 3 ? 1 : 2);
                for (int j = MAX(y - 15, 0); j < MIN(y + 17, CN); j++)
                    for (int i = MAX(x - 15, 0); i < MIN(x + 17, CN); i++) {
                        int far_ = MAX(ABS(i - x), ABS(j - y)) + MIN(ABS(i - x), ABS(j - y)) / 2;
                        if (far_ < 16)
                            c->cover[s][j][i] = (uint8_t)MIN(c->cover[s][j][i] + strong * (16 - far_) / 16, 255);
                    }
            }
}
static void c_worth(struct city *c)     /* land and crime */
{
    static const int16_t nice[KINDS] = { [K_TREES] = 60, [K_WATER] = 60, [K_PARK] = 260, [K_FOUNTAIN] = 320, [K_SCHOOL] = 60, [K_HALL] = 300, [K_STATUE] = 700, [K_STADIUM] = 140,
                                         [K_RUBBLE] = -120, [K_FLAME] = -300 };
    int n = 0;
    c->mean_smoke = c->mean_crime = c->mean_value = 0;
    static int16_t crowd[CN][CN];
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++)
            c_rough[y][x] = (int16_t)(c_zone(c->kind[y][x]) ? c->lvl[y][x] * 45 : 0);
    c_blur(3);
    memcpy(crowd, c_rough, sizeof crowd);
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++)
            c_rough[y][x] = nice[c->kind[y][x]];
    c_blur(2);
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++) {
            int v = 45 + c_rough[y][x] + crowd[y][x] / 2 + c->cover[2][y][x] / 10 - c->smoke[y][x] * 3 / 4 - c->crime[y][x] / 3;
            c->value[y][x] = (uint8_t)MIN(MAX(v, 0), 255);
            int bad = crowd[y][x] * 5 / 4 + 30 - c->value[y][x] / 3 - c->cover[0][y][x];
            c->crime[y][x] = (uint8_t)MIN(MAX(crowd[y][x] ? bad : 0, 0), 255);
            if (c_zone(c->kind[y][x]) && c->lvl[y][x])
                n++, c->mean_smoke += c->smoke[y][x], c->mean_crime += c->crime[y][x], c->mean_value += c->value[y][x];
        }
    if (n)
        c->mean_smoke /= n, c->mean_crime /= n, c->mean_value /= n;
}
static void c_count(struct city *c)
{
    int32_t *who[3] = { &c->people, &c->shop_jobs, &c->work_jobs };
    c->people = c->shop_jobs = c->work_jobs = c->no_road = c->flames = 0;
    memset(c->count, 0, sizeof c->count);
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++) {
            int k = c->kind[y][x];
            c->flames += k == K_FLAME;
            if (c->part[y][x])
                continue;
            c->count[k]++;
            if (c_zone(k)) {
                *who[k - K_HOME] += c_folk[k - K_HOME][c->lvl[y][x]];
                c->no_road += c->reach[y][x] > 3;
            }
        }
    /* what is wanted: of 100 */
    int jobs = c->shop_jobs + c->work_jobs, rates = (7 - c->tax) * 5;
    int homes = jobs * 2 + 160 - c->people, shops = c->people * 26 / 100 + 12 - c->shop_jobs, works = c->people * 34 / 100 + 60 - c->work_jobs;
    c->demand[0] = homes * 260 / (c->people + 300) + rates;
    c->demand[1] = shops * 260 / (c->shop_jobs + 60) + rates;
    c->demand[2] = works * 260 / (c->work_jobs + 80) + rates;
    if (c->people > 9000 && !c->count[K_STADIUM])
        c->demand[0] = MIN(c->demand[0], 0);
    for (int i = 0; i < 3; i++)
        c->demand[i] = MIN(MAX(c->demand[i], -100), 100);
    /* the books */
    c->income = (int32_t)((int64_t)(c->people + jobs * 2) * c->tax * (60 + c->mean_value) / 1050);
    c->share = (int32_t)((int64_t)c->income * c->people / (c->people + 16000));     /* the bigger the place, the more the county wants */
    c->fuel = c->count[K_COAL] * 60 + MIN(c->need, c->supply) / 4;
    c->cost[0] = (c->count[K_ROAD] + c->count[K_ROADWIRE] + c->count[K_BRIDGE] * 4) * c->funds[0] / 100;
    c->cost[1] = c->count[K_POLICE] * 140 * c->funds[1] / 100;
    c->cost[2] = c->count[K_FIRE] * 140 * c->funds[2] / 100;
    c->cost[3] = c->count[K_SCHOOL] * 160 * c->funds[3] / 100;
    /* what they think */
    int learnt = 0, homes_n = 0;
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++)
            if (c->kind[y][x] == K_HOME && c->lvl[y][x])
                homes_n++, learnt += c->cover[2][y][x] > 20;
    c->gripe[0] = MIN(c->mean_smoke, 100), c->gripe[1] = MIN(c->mean_crime, 100), c->gripe[2] = MIN(c->jams * 2, 100);
    c->gripe[3] = MIN(MAX((c->tax - 7) * 14, 0), 100);
    int zones = c->count[K_HOME] + c->count[K_SHOP] + c->count[K_WORK] + 1;
    c->gripe[4] = MIN(c->dark * 200 / zones, 100);
    c->gripe[5] = c->people ? MIN(MAX((c->people / 2 - jobs) * 200 / c->people, 0), 100) : 0;
    c->gripe[6] = homes_n > 25 ? 100 - learnt * 100 / homes_n : 0;
    int sum = 0;
    for (int i = 0; i < 7; i++)
        sum += c->gripe[i] * (i == 6 ? 1 : 2);
    c->happy = MAX(100 - sum / 6, 2);
}
static int c_smoke_mind(const struct city *c, int x, int y) { return c->smoke[y][x] > 40 ? c->smoke[y][x] - 40 : 0; }
static void c_grow(struct city *c, int x, int y)
{
    int k = c->kind[y][x], lvl = c->lvl[y][x], value = c->value[y][x];
    if (!c_zone(k) || c->part[y][x])
        return;
    int s = c->demand[k - K_HOME];
    if (k == K_HOME)
        s += (value - 50) / 3 - c_smoke_mind(c, x, y) - c->crime[y][x] / 3 + c->cover[2][y][x] / 12 + (c->trip[y][x] || lvl == 0 ? 5 : -45);
    else if (k == K_SHOP)
        s += (value - 50) / 3 - c->crime[y][x] / 3 + c_smoke_mind(c, x, y) / -3;
    else
        s += 5;
    if (!c->power[y][x])
        s = -90;
    if (c->reach[y][x] > 3)
        s = MIN(s, lvl ? -70 : -100);
    int top = k == K_WORK ? value > 30 || s > 40 ? 4 : 3 : value < 48 ? 1 : value < 66 ? 2 : value < 88 ? 3 : 4;
    if (c->people < (lvl == 1 ? 120 : lvl == 2 ? 900 : lvl == 3 ? 3500 : 0))
        top = MIN(top, lvl);            /* a village has no towers */
    if (s > 0 && lvl < top && c_rand(c, 100) < 7 + s / 4) {
        if (lvl < 3) {
            c_put(c, k, x, y, lvl + 1);
        } else {                        /* four together make a big one */
            for (int j = 0; j < 2; j++)
                for (int i = 0; i < 2; i++)
                    if (!c_in(x + i, y + j) || c->kind[y + j][x + i] != k || c->lvl[y + j][x + i] != 3)
                        return;
            c_put(c, k, x, y, 4);
        }
    } else if (s < -25 && lvl && c_rand(c, 100) < MIN(-s / 9, 9)) {
        if (lvl == 4) {
            for (int i = 0; i < 4; i++)
                c_put(c, k, x + (i & 1), y + (i >> 1), 2);
        } else {
            c_put(c, k, x, y, lvl - 1);
        }
    }
}
static void c_burn(struct city *c)
{
    bool was = c->flames > 0;
    c->flames = 0;
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++) {
            if (c->kind[y][x] != K_FLAME)
                continue;
            int help = c->cover[1][y][x];
            for (int d = 0; d < 4; d++) {
                int nx = x + c_dx[d], ny = y + c_dy[d];
                if (c_in(nx, ny) && c_burns(c->kind[ny][nx]) && c_rand(c, 1000) < MAX(70 - help / 3, 2))
                    c_wreck(c, nx, ny, K_FLAME);
            }
            int less = 1 + help / 70;
            if (c->lvl[y][x] <= less)
                c_put(c, c_rand(c, 3) ? K_RUBBLE : K_GRASS, x, y, 0);
            else
                c->lvl[y][x] = (uint8_t)(c->lvl[y][x] - less), c->flames++;
        }
    if (was && !c->flames)
        c_tell(c, N_FIREOUT, -1, -1);
}
static void c_set_fire(struct city *c)  /* somewhere that burns */
{
    for (int i = 0; i < 400; i++) {
        int x = c_rand(c, CN), y = c_rand(c, CN);
        if (c->kind[y][x] >= K_HOME && c_burns(c->kind[y][x]) && (c->lvl[y][x] || c->kind[y][x] >= K_POLICE)) {
            c_wreck(c, x, y, K_FLAME);
            c->flames++;
            c_tell(c, N_FIRE, x, y);
            return;
        }
    }
}
static void c_let_loose(struct city *c, int kind)       /* 1 a whirlwind, 2 a cat: a few streets from where people are, so it is seen to come */
{
    int bx = CN / 2, by = CN / 2;
    for (int i = 0; i < 300; i++) {
        int x = c_rand(c, CN), y = c_rand(c, CN);
        if (c_zone(c->kind[y][x]) && c->lvl[y][x]) {
            bx = x, by = y;
            break;
        }
    }
    int side = c_rand(c, 4), a = c_rand(c, 7) - 3, away = side & 1 ? 7 : -7;
    int ax = bx + (side & 2 ? away : a), ay = by + (side & 2 ? a : away);
    c->act = (struct c_actor){ (uint8_t)kind, 0, 0, false, 0, 0, MIN(MAX(ax, 0), CN - 1) * 256, MIN(MAX(ay, 0), CN - 1) * 256, bx * 256, by * 256 };
    c_tell(c, kind == 1 ? N_TWISTER : N_CAT, bx, by);
}
static void c_cat_aim(struct city *c, struct c_actor *a, int from, int to, bool building)
{
    int x = a->x / 256, y = a->y / 256;
    for (int i = 0; i < 40; i++) {
        int nx = x + c_rand(c, 2 * to + 1) - to, ny = y + c_rand(c, 2 * to + 1) - to;
        if (!c_in(nx, ny) || MAX(ABS(nx - x), ABS(ny - y)) < from)
            continue;
        a->gx = nx * 256 + 128, a->gy = ny * 256 + 128;
        if (!building || c->kind[ny][nx] >= K_HOME)
            break;
    }
}
/* He walks to somewhere, sits, washes, crouches with his tail going, and
 * pounces on a building; after half a minute he leaves the way cats do. */
static void c_cat(struct city *c)
{
    struct c_actor *a = &c->act;
    int dx = a->gx - a->x, dy = a->gy - a->y, far_ = MAX(ABS(dx), ABS(dy));
    if (dx != dy && a->pose != CAT_AWAY)
        a->back = dx < dy;
    if (a->pose == CAT_WALK) {
        if (far_ > 44) {
            a->x += dx * 44 / far_, a->y += dy * 44 / far_;
            int x = a->x / 256, y = a->y / 256;
            if (c->kind[y][x] >= K_HOME && c_rand(c, 14) == 0)
                c_wreck(c, x, y, K_RUBBLE);
            return;
        }
        a->pose = CAT_SIT, a->left = (uint8_t)(10 + c_rand(c, 10));
        return;
    }
    if (a->pose == CAT_AWAY) {
        a->high += 16;
        if (a->high > 400)
            a->kind = 0;
        return;
    }
    if (a->pose == CAT_LEAP && a->left) {               /* eight ticks through the air */
        static const uint8_t arc[9] = { 0, 14, 24, 32, 36, 36, 30, 18, 6 };
        a->x += dx / a->left, a->y += dy / a->left;
        a->high = arc[a->left];
    }
    if (a->left && --a->left)
        return;
    int next = c_rand(c, 10);
    switch (a->pose) {
    case CAT_SIT:
        if (a->ticks > 300)
            a->pose = CAT_AWAY;
        else if (next < 3)
            a->pose = CAT_WASH, a->left = 18;
        else if (next < 8)
            a->pose = CAT_CROUCH, a->left = 9, c_cat_aim(c, a, 2, 4, true);
        else
            a->pose = CAT_WALK, c_cat_aim(c, a, 4, 9, false);
        break;
    case CAT_WASH:   a->pose = CAT_SIT, a->left = 6; break;
    case CAT_CROUCH: a->pose = CAT_LEAP, a->left = 8; break;
    case CAT_LEAP: {
        a->x = a->gx, a->y = a->gy, a->high = 0;
        for (int i = 0; i < 3; i++) {                   /* what he lands on, and something beside it */
            int x = a->x / 256 + (i ? c_rand(c, 3) - 1 : 0), y = a->y / 256 + (i ? c_rand(c, 3) - 1 : 0);
            if (c_in(x, y) && c->kind[y][x] > K_FLAME)
                c_wreck(c, x, y, K_RUBBLE);
        }
        a->pose = CAT_LAND, a->left = 5;
        break;
    }
    default:         a->pose = CAT_SIT, a->left = (uint8_t)(8 + c_rand(c, 14)); break;
    }
}
static void c_act(struct city *c)       /* 10 times a second, whatever the speed */
{
    struct c_actor *a = &c->act;
    if (!a->kind)
        return;
    int dx = a->gx - a->x, dy = a->gy - a->y, far_ = MAX(ABS(dx), ABS(dy)), pace = 70;
    a->ticks++;
    if (a->kind == 2) {
        c_cat(c);
        return;
    }
    if (far_ > pace) {
        a->x += dx * pace / far_, a->y += dy * pace / far_;
    } else if (a->ticks > 170) {         /* it has had enough */
        a->kind = 0;
        return;
    } else {
        int nx = a->x + (c_rand(c, 25) - 12) * 256, ny = a->y + (c_rand(c, 25) - 12) * 256;
        a->gx = MIN(MAX(nx, 0), CN * 256 - 1), a->gy = MIN(MAX(ny, 0), CN * 256 - 1);
    }
    int x = a->x / 256, y = a->y / 256;
    if (c->kind[y][x] > K_FLAME && c_rand(c, 3))
        c_wreck(c, x, y, c_rand(c, 12) ? K_RUBBLE : K_FLAME);
}
static int c_year(const struct city *c)         /* what a year brings, all told */
{
    return c->income - c->share - c->fuel - c->cost[0] - c->cost[1] - c->cost[2] - c->cost[3] - (c->loan > 0 ? 600 : 0);
}
static void c_month(struct city *c)
{
    static const int32_t ranks[6] = { 300, 1500, 5000, 12000, 30000, 60000 };
    int year = c_year(c), m = c->month % 12;
    c->money += year * (m + 1) / 12 - year * m / 12;
    if (c->loan > 0 && (c->loan -= 50) <= 0)
        c->loan = 0, c_tell(c, N_LOAN, -1, -1);
    c->month++;
    memmove(c->past[0], c->past[0] + 1, sizeof c->past - sizeof(int32_t));
    int32_t now[6] = { c->people, c->shop_jobs, c->work_jobs, c->money, c->mean_smoke, c->mean_crime };
    for (int i = 0; i < 6; i++)
        c->past[i][C_MONTHS - 1] = now[i];
    if (c->rank < 6 && c->people >= ranks[c->rank]) {
        c_tell(c, N_VILLAGE + c->rank, -1, -1);
        c->rank++;
    } else if (c->people >= 2000 && !(c->gifts & 1)) {
        c->gifts |= 1, c_tell(c, N_HALL, -1, -1);
    } else if (c->people >= 8000 && !(c->gifts & 2)) {
        c->gifts |= 2, c_tell(c, N_STATUE, -1, -1);
    } else if (c->month % 3 == 0) {     /* what bothers them most */
        int zones = c->count[K_HOME] + c->count[K_SHOP] + c->count[K_WORK], what = N_NONE;
        if (c->money < 0)
            what = N_POOR;
        else if (zones > 3 && !c->supply)
            what = N_POWER;
        else if (c->dark > zones / 8 + 1)
            what = N_DARK;
        else if (c->no_road > zones / 8 + 1)
            what = N_ROADS;
        else if (c->people > 9000 && !c->count[K_STADIUM])
            what = N_STADIUM;
        else if (c->people > 500 && !c->count[K_FIRE])
            what = N_FIRES;
        else if (c->mean_crime > 40)
            what = N_POLICE;
        else if (c->people > 800 && c->gripe[6] > 60)
            what = N_SCHOOL;
        else if (c->tax > 10)
            what = N_TAXES;
        else if (c->mean_smoke > 55)
            what = N_SMOKE;
        else if (c->jams > 25)
            what = N_JAMS;
        else {
            int best = 0;
            for (int i = 1; i < 3; i++)
                best = c->demand[i] > c->demand[best] ? i : best;
            if (c->demand[best] > 45)
                what = N_HOMES + best;
        }
        if (what && (what != c->news[0] || c->month % 12 == 0))
            c_tell(c, what, -1, -1);
    }
    /* luck */
    int built = c->count[K_HOME] + c->count[K_SHOP] + c->count[K_WORK];
    if (!c->flames && c->people > 600 && c_rand(c, 2600 - 700 * c->hard) < MIN(built / 6 + 2, 60))
        c_set_fire(c);
    if (!c->act.kind && c->people > 3000 && c_rand(c, 420 - 120 * c->hard) == 0)
        c_let_loose(c, 1 + c_rand(c, 2));
    for (int i = 0; i < 2; i++) {       /* the woods creep back */
        int x = c_rand(c, CN), y = c_rand(c, CN), d = c_rand(c, 4);
        if (c->kind[y][x] == K_TREES && c_in(x + c_dx[d], y + c_dy[d]) && c->kind[y + c_dy[d]][x + c_dx[d]] == K_GRASS && c_rand(c, 4) == 0)
            c_put(c, K_TREES, x + c_dx[d], y + c_dy[d], 0);
    }
    if (c->funds[0] < 60 && c_rand(c, 100) > c->funds[0])       /* roads nobody mends */
        for (int i = 0; i < 40; i++) {
            int x = c_rand(c, CN), y = c_rand(c, CN);
            if (c->kind[y][x] == K_ROAD) {
                c_put(c, K_RUBBLE, x, y, 0);
                break;
            }
        }
}
static void c_work_out(struct city *c)  /* all that is not saved */
{
    c_roads(c), c_electricity(c), c_air(c), c_cover(c), c_worth(c), c_count(c);
    c->changed = true;
}
static void c_step(struct city *c)      /* a sixteenth of a month */
{
    int p = c->phase;
    if (p == 0)
        c_electricity(c);
    else if (p == 1)
        c_roads(c);
    else if (p == 2)
        c_travel(c);
    else if (p == 3)
        c_air(c);
    else if (p == 4)
        c_cover(c), c_worth(c);
    else if (p == 5)
        c_count(c);
    else if (p < 14) {                  /* an eighth of the town at a time, all over */
        for (int i = p - 6; i < CN * CN; i += 8) {
            int at = i * 29 % (CN * CN);
            c_grow(c, at % CN, at / CN);
        }
    } else if (p == 14) {
        c_count(c);
    } else {
        c_month(c);
    }
    if (p % 4 == 3)
        c_burn(c);
    c->phase = (uint8_t)((p + 1) & 15);
}
static bool c_borrow(struct city *c)
{
    if (c->loan > 0)
        return false;
    c->loan = 6000;                     /* 5,000, paid back at 600 a year for ten */
    c->money += 5000;
    return true;
}
static const char *c_rank(const struct city *c)
{
    static const char *const names[7] = { "Hamlet", "Village", "Town", "Big Town", "City", "Great City", "Metropolis" };
    return c->people ? names[c->rank] : "Empty land";
}

/* ---- files ---- */
enum { C_FILE = 8 + 24 + 4 * 4 + 5 + 4 + 6 * CN * CN + 6 * C_MONTHS * 4 };
static uint8_t *c_le(uint8_t *b, uint32_t v) { for (int i = 0; i < 4; i++) *b++ = (uint8_t)(v >> 8 * i); return b; }
static uint32_t c_get(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
static int c_save(const struct city *c, uint8_t *b)     /* room for C_FILE */
{
    uint8_t *was = b;
    memcpy(b, "NIMBY-1\n", 8), b += 8;
    memcpy(b, c->name, 24), b += 24;
    b = c_le(b, c->seed), b = c_le(b, (uint32_t)c->money), b = c_le(b, (uint32_t)c->loan), b = c_le(b, (uint32_t)c->month);
    *b++ = c->phase, *b++ = c->tax, *b++ = c->hard, *b++ = c->rank, *b++ = c->gifts;
    memcpy(b, c->funds, 4), b += 4;
    const void *maps[6] = { c->kind, c->lvl, c->var, c->part, c->traffic, c->trip };
    for (int i = 0; i < 6; i++)
        memcpy(b, maps[i], CN * CN), b += CN * CN;
    for (int i = 0; i < 6; i++)
        for (int j = 0; j < C_MONTHS; j++)
            b = c_le(b, (uint32_t)c->past[i][j]);
    return (int)(b - was);
}
static bool c_load(struct city *c, const uint8_t *b, int n)     /* false: not one, and c is as it was */
{
    if (n != C_FILE || memcmp(b, "NIMBY-1\n", 8))
        return false;
    memset(c, 0, sizeof *c);
    b += 8;
    memcpy(c->name, b, 23), b += 24;
    c->seed = c_get(b), c->money = (int32_t)c_get(b + 4), c->loan = (int32_t)c_get(b + 8), c->month = (int32_t)c_get(b + 12), b += 16;
    c->seed += !c->seed, c->money = MIN(MAX(c->money, -100000000), 100000000), c->loan = MIN(MAX(c->loan, 0), 6000), c->month = MIN(MAX(c->month, 0), 100000);
    c->phase = b[0] & 15, c->tax = (uint8_t)MIN(b[1], 20), c->hard = (uint8_t)MIN(b[2], 2), c->rank = (uint8_t)MIN(b[3], 6), c->gifts = b[4] & 3, b += 5;
    for (int i = 0; i < 4; i++)
        c->funds[i] = (uint8_t)MIN(b[i], 100);
    b += 4;
    void *maps[6] = { c->kind, c->lvl, c->var, c->part, c->traffic, c->trip };
    for (int i = 0; i < 6; i++)
        memcpy(maps[i], b, CN * CN), b += CN * CN;
    for (int i = 0; i < 6; i++)
        for (int j = 0; j < C_MONTHS; j++, b += 4)
            c->past[i][j] = MIN(MAX((int32_t)c_get(b), -100000000), 100000000);
    /* nothing on the map that could not be */
    static uint8_t whole[CN][CN];
    memset(whole, 0, sizeof whole);
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++) {
            int k = c->kind[y][x], l = c->lvl[y][x];
            if (whole[y][x])
                continue;
            bool ok = k < KINDS && !c->part[y][x] && l <= (c_zone(k) ? 4 : k == K_FLAME ? 20 : 0);
            int s = ok ? c_size(k, l) : 1;
            for (int j = 0; j < s && ok; j++)
                for (int i = 0; i < s && ok; i++)
                    ok = c_in(x + i, y + j) && !whole[y + j][x + i] && c->kind[y + j][x + i] == k && c->lvl[y + j][x + i] == l && c->part[y + j][x + i] == i + 4 * j;
            for (int j = 0; j < s; j++)
                for (int i = 0; i < s; i++)
                    if (ok)
                        whole[y + j][x + i] = 1;
            if (!ok)
                c->kind[y][x] = K_RUBBLE, c->lvl[y][x] = c->part[y][x] = 0, whole[y][x] = 1;
        }
    c_work_out(c);
    return true;
}
