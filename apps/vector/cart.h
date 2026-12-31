/*
 * The Ore Run (original): the one level that is ridden. The track is laid of
 * boxes nobody can stand on (style 0, F_SHOW): from x, top, z on by mx, rise,
 * mz, the piece from my along the way to my + 2 hz. The cart goes by itself, a
 * place `s` along the way; he jumps, cart and all, and he spins.
 */
enum { R_RAIL = 1, R_GAP, R_HIGH, R_FAST };     /* box.arg; R_GAP: air, but the way still goes there; R_HIGH: a second track, over the first */
enum { R_SAFE = 1, R_LOOSE = 2 };               /* box.phase; loose: it does not stay once he has been over it */
enum { CART = 1350, CART_FAST = 2150, HOP = 2100, HOP_UP = 90, HOP_DOWN = 125, WAKES = 64 * P };

static bool along(const struct box *b, int32_t s) { return s >= b->my && s < b->my + 2 * b->hz; }
static int32_t rail_y(const struct box *b, int32_t s) { return b->top + (int32_t)((int64_t)b->rise * (s - b->my) / (2 * b->hz)); }
static int slope_of(const struct box *b) { return (int)((int64_t)b->rise * 256 / (2 * b->hz)); }
/* The piece of the way at s (the last one, past the end), and where that is. */
static int way_at(const struct level *l, int32_t s, int32_t *x, int32_t *y, int32_t *z)
{
    int last = 0;
    for (int i = 0; i < l->nbox; i++) {
        const struct box *b = &l->box[i];
        if (!b->arg || b->arg == R_HIGH || b->style) continue;
        last = i;
        if (along(b, s)) break;
    }
    const struct box *b = &l->box[last];
    int32_t d = MAX(0, MIN(2 * b->hz, s - b->my));
    *x = b->x + (int32_t)((int64_t)b->mx * d / (2 * b->hz)), *z = b->z + (int32_t)((int64_t)b->mz * d / (2 * b->hz)), *y = rail_y(b, b->my + d);
    return last;
}
static void cart_put(const struct level *l, struct world *w, int32_t s)
{
    w->s = s, w->v = 1200;
    way_at(l, s, &w->x, &w->y, &w->z);
    for (int i = 0; i < l->nfoe; i++)           /* what is still to come, comes again */
        if (l->foe[i].a > s) w->foe[i].state = 0, w->foe[i].t = 0, w->foe[i].vx = l->foe[i].a;
}
static void cart_step(const struct level *l, struct world *w, const struct in *in)
{
    int press = in->keys & ~w->was;
    w->was = (uint8_t)in->keys;
    int32_t gx, gy, gz;
    const struct box *b = &l->box[way_at(l, w->s, &gx, &gy, &gz)];
    if (w->done) w->v = MAX(w->ground ? 0 : 900, w->v - 32);          /* the brakes were his feet */
    else if (w->ground || w->v < CART / 2) w->v = toward(w->v, MAX(1150, MIN(2300, (b->arg == R_FAST ? CART_FAST : CART) - slope_of(b) * 2)), b->arg == R_FAST ? 26 : 12);
    if (w->ground && b->phase & R_SAFE) w->ss = b->my + P;
    w->s += w->v;
    int32_t y = w->y, h = 0, was = 0;
    int on = -1;
    b = &l->box[way_at(l, w->s, &w->x, &gy, &w->z)];
    w->yaw = (uint16_t)fatan(b->mx, b->mz);
    w->vx = w->v * fsin(w->yaw) >> 14, w->vz = w->v * fcos(w->yaw) >> 14;
    if (press & IN_JUMP) w->want = 9;
    if (w->want) {
        w->want--;
        if (w->ground || w->coyote) w->vy = MAX(w->vy, 0) / 2 + HOP, w->ground = 0, w->coyote = 0, w->want = 0, w->sprung = 0, w->events |= E_JUMP;
    }
    if (press & IN_SPIN && !w->spin) w->spin = SPIN + 14, w->events |= E_SPIN;
    if (w->spin) w->spin--;
    if (w->coyote) w->coyote--;
    if (!w->ground) {
        w->vy -= w->vy <= 0 ? HOP_DOWN : !(in->keys & IN_JUMP) && !w->sprung ? HOP_UP * 5 / 2 : HOP_UP;
        w->vy = MAX(w->vy, -FAST), w->y += w->vy;
    }
    for (int i = 0; i < l->nbox; i++) {
        const struct box *r = &l->box[i];
        if (!r->arg || r->arg == R_GAP || r->style || !along(r, w->s)) continue;
        int32_t to = rail_y(r, w->s), up = slope_of(r) * w->v / 256;
        if (w->ground ? ABS(to - y) < P * 3 / 2 : w->vy <= up && y >= to - up - P / 4 && w->y <= to) if (on < 0 || to > h) on = i, h = to, was = up;
    }
    if (on >= 0) {
        if (!w->ground && w->vy < -500) w->events |= E_LAND;
        w->y = h, w->vy = was, w->ground = 1, w->coyote = 6, w->sprung = 0;
    } else {
        w->ground = 0;                          /* and off the end it goes, as it was going */
    }
    for (int i = 0; i < l->nbox; i++) {         /* one more of them gives way behind him */
        int32_t end = l->box[i].my + 2 * l->box[i].hz + 2 * P;
        if (l->box[i].phase & R_LOOSE && !l->box[i].style && w->s >= end && w->s - w->v < end) w->events |= E_CRACK;
    }
    w->on = -1;
    while (w->at + 1 < l->npath && l->box[l->path[w->at + 1]].my <= w->s) w->at++;
    if (w->y < gy - 13 * P) fell(w);
}
/* What is on the line: a truck somebody left there, a crab in one of its own, coming the other way; and what hangs over it. a: where on the way, b: how high, c: how fast. */
static void cart_foes(const struct level *l, struct world *w)
{
    for (int i = 0; i < l->nfoe; i++) {
        const struct foedef *d = &l->foe[i];
        struct foe *f = &w->foe[i];
        if (f->state) { if (f->t < 200) f->t++; continue; }
        if (!f->vx) f->vx = d->a;
        if (d->kind == C_CRAB && f->vx - w->s < WAKES && f->vx > w->s - 20 * P) f->vx -= d->c;
        int32_t q = 0;
        const struct box *b = &l->box[way_at(l, f->vx, &f->x, &f->y, &f->z)];
        f->yaw = (int16_t)(fatan(b->mx, b->mz) + 32768), f->y += d->b;
        if (d->kind == C_DRONE) f->y += fsin((int)(w->time * 700)) * (P / 2) >> 14, q = P / 2;
        int32_t ds = f->vx - w->s, dy = w->y - f->y;
        if (ABS(ds) > 3 * P || dy > 2 * P || dy < -2 * P - q) continue;
        if (w->spin > 14 && ABS(ds) < 11 * P / 4) f->state = 1, f->t = 0, w->events |= E_BONK, w->kills++;
        else if (ABS(ds) > 3 * P / 2) continue;
        else if (!w->ground && w->vy < 0 && dy > P / 2) f->state = 2, f->t = 0, w->vy = HOP * 7 / 8, w->sprung = 1, w->events |= E_BONK | E_SPRING, w->kills++;
        else if (!w->safe && !w->down && !w->done) {
            f->state = 1, f->t = 0, w->events |= E_HURT | E_CLANG, w->safe = 90, w->v = w->v * 2 / 3;
            if (w->cells) w->cells--;
            if (!w->cells) w->down = 70;
        }
    }
}
