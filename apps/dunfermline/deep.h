#pragma once
/*
 * More about each player (5; docs/DUNFERMLINE.md): twenty-four abilities out
 * of twenty, worked out from what game.h keeps of him and from who he is, so
 * that they need no room in a file and a game from before has them too; his
 * last seasons, which do; and what each of the eleven is told to do.
 */
enum { ABLES = 24, G_BALL = 0, G_STOP = 6, G_BODY = 12, G_MIND = 18 };
static const char *const d_group[2][4] = { { "On the ball", "Winning it back", "Body", "Mind" }, { "With his feet", "In goal", "Body", "Mind" } };
static const char *const d_name[2][ABLES] = {
    { "Passing", "Crossing", "First touch", "Dribbling", "Finishing", "Long shots", "Tackling", "Marking", "Heading", "Positioning", "Blocking", "Reading", "Pace", "Stamina", "Strength", "Jumping", "Agility", "Toughness", "Nerve", "Leadership", "Vision", "Effort", "Cool head", "Reliability" },
    { "Passing", "Long kicks", "First touch", "Dribbling", "Finishing", "Throwing", "Handling", "Reflexes", "High balls", "Positioning", "Rushing out", "Shouting", "Pace", "Stamina", "Strength", "Jumping", "Agility", "Toughness", "Nerve", "Leadership", "Vision", "Effort", "Cool head", "Reliability" } };
enum { AB_CROSS = 1, AB_NERVE = 18, AB_LEAD = 19 };
static int d_own(const struct man *m, int k)    /* -9 to 9: his own, and the same all his life */
{
    uint32_t h = (m->first * 2654435761u) ^ (m->last * 1664525u) ^ (m->born * 1013904223u) ^ (uint32_t)k * 374761393u;
    h = (h ^ h >> 15) * 1274126177u;
    return (int)((h >> 13) % 19) - 9;
}
static int d_able(const struct man *m, int k)   /* 1 to 20 */
{
    const uint8_t *s = m->sk;
    bool gk = m->pos == 1;
    int age = f_age(m), v = 50;
    switch (k) {
    case 0: v = gk ? 30 + s[KEEP] / 4 : s[PASS]; break;
    case 1: v = gk ? 20 + s[KEEP] * 6 / 10 : (s[PASS] * 3 + s[SKIL] * 2) / 5 + (m->pos & (1 << R_MR | 1 << R_ML) ? 14 : m->pos & (1 << R_DR | 1 << R_DL) ? 5 : -12); break;
    case 2: v = gk ? 25 + s[KEEP] / 4 : (s[SKIL] * 2 + s[PASS]) / 3; break;
    case 3: v = gk ? 12 : (s[SKIL] * 3 + s[PACE]) / 4; break;
    case 4: v = gk ? 8 : s[SHOT]; break;
    case 5: v = gk ? 20 + s[KEEP] / 2 : (s[SHOT] * 3 + s[PASS] * 2) / 5; break;
    case 6: v = gk ? s[KEEP] : s[TACK]; break;
    case 7: v = gk ? s[KEEP] : (s[TACK] * 4 + m->steady) / 5; break;
    case 8: v = gk ? s[KEEP] - 4 : s[HEAD]; break;
    case 9: v = (gk ? s[KEEP] : s[TACK]) * 2 / 3 + MIN(age, 32) - 8; break;
    case 10: v = gk ? s[KEEP] - 6 : (s[TACK] * 2 + s[HEAD]) / 3; break;
    case 11: v = (gk ? s[KEEP] : (s[TACK] + s[PASS]) / 2) * 3 / 4 + MIN(age, 33) / 2 + 2; break;
    case 12: v = gk ? 30 + s[PACE] / 3 : s[PACE]; break;
    case 13: v = gk ? 40 + s[STAM] / 4 : s[STAM]; break;
    case 14: v = 34 + s[HEAD] / 3 + lim(age - 18, 0, 10); break;
    case 15: v = gk ? s[KEEP] * 3 / 4 + 8 : (s[HEAD] * 2 + s[PACE]) / 3 + 4; break;
    case 16: v = gk ? s[KEEP] * 3 / 4 + 6 : (s[PACE] + s[SKIL]) / 2 + 2; break;
    case 17: v = 100 - m->glass; break;
    case 18: v = m->steady * 2 / 3 + lim(age - 17, 0, 14) + m->caps / 6 + 12; break;
    case 19: v = 8 + lim(age - 17, 0, 15) * 3 + m->steady / 4 + m->caps / 5; break;
    case 20: v = gk ? 30 + s[KEEP] / 4 : (s[PASS] * 2 + s[SKIL]) / 3; break;
    case 21: v = 30 + s[STAM] / 3 + m->steady / 5; break;
    case 22: v = 12 + (100 - m->temper) * 88 / 100; break;
    default: v = m->steady; break;
    }
    return lim((v + d_own(m, k) * (k == 19 || k == 21 || k == 14 ? 2 : 1) + 2) / 5, 1, 20);
}

/* ---- his last seasons ---- */
static void d_forget(int i) { memset(XD.was[i], 0, sizeof XD.was[i]), XD.apps[i] = XD.goals[i] = XD.helps[i] = 0; }
static void d_keep(int i, bool summer)          /* what he has done for the club he is at, since he came or since July */
{
    const struct man *m = &W.man[i];
    int apps = m->apps + m->subs - XD.apps[i], goals = m->goals - XD.goals[i], helps = m->helps - XD.helps[i];
    if (m->last && m->club < CLUBS && apps > 0) {
        memmove(&XD.was[i][1], &XD.was[i][0], (YEARS - 1) * sizeof(struct season));
        XD.was[i][0] = (struct season){ W.year, m->club, (uint8_t)lim(apps, 0, 255), (uint8_t)lim(goals, 0, 255), (uint8_t)lim(helps, 0, 255), (uint8_t)lim(f_avg(m), 0, 100) };
    }
    XD.apps[i] = summer ? 0 : (uint8_t)(m->apps + m->subs), XD.goals[i] = summer ? 0 : m->goals, XD.helps[i] = summer ? 0 : m->helps;
}

/* ---- what each of the eleven is told ---- */
static const char *const d_run[RUNS] = { "Keeps his place", "Gets forward", "Stays back", "Roams" };
static int d_told(int slot) { return slot > 0 && slot < 11 ? XD.run[slot] % RUNS : 0; }

/* ---- in a file ---- */
static void d_fresh(void) { memset(&XD, 0, sizeof XD), memcpy(XD.magic, "DfD1", 4); }
static uint32_t d_sum(void)
{
    const uint8_t *b = (const uint8_t *)&XD;
    uint32_t s = 2166136261u;
    for (size_t i = 0; i < __builtin_offsetof(struct deep, sum); i++)
        s = (s ^ b[i]) * 16777619u;
    return s;
}
static bool d_sound(void)
{
    if (memcmp(XD.magic, "DfD1", 4) || XD.sum != d_sum())
        return false;
    for (int i = 0; i < MEN; i++)
        for (int k = 0; k < YEARS; k++)
            if (XD.was[i][k].year && XD.was[i][k].club >= CLUBS)
                return false;
    return true;
}
