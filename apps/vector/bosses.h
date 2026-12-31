#pragma once
/*
 * The four that are in the way (original). Each has a boss box, the last one
 * on the way, to fight on; it wakes when VECTOR is on it. States: 0 asleep,
 * 98 going to pieces, 99 gone; the others are its own.
 */
enum { ARENA = 12 * P };
enum { H_AIM = 1, H_CHARGE, H_STUCK, H_SHAKE };                         /* the Harvester */
enum { M_LIFT = 1, M_DROP, M_DOWN, M_SHAKE };                           /* the Foreman */
enum { W_ROUND = 1, W_STUNNED, W_SHAKE };                               /* the Warden */
enum { N_FLOAT = 1, N_FALLEN, N_SHAKE };                                /* the Null */
static int boss_lives(int kind) { return kind == C_HARVESTER ? 3 : kind == C_FOREMAN ? 4 : kind == C_WARDEN ? 3 : 5; }

static void boss_state(struct boss *b, int s) { b->state = (int16_t)s, b->t = 0; }
static void boss_again(const struct level *l, struct world *w)          /* he is back at the checkpoint: it mends itself, but for one */
{
    if (l->boss < 0 || w->b.state >= 98)
        return;
    int hits = w->b.hits;
    w->b = (struct boss){ .x = l->foe[l->boss].x, .y = l->foe[l->boss].y, .z = l->foe[l->boss].z, .hx = l->foe[l->boss].x, .hz = l->foe[l->boss].z };
    w->b.hits = (int16_t)(hits ? hits - 1 : 0), w->boss_on = 0;
}
static bool boss_open(int kind, const struct boss *b) { return (kind == C_HARVESTER && b->state == H_STUCK) || (kind == C_FOREMAN && b->state == M_DOWN) || (kind == C_WARDEN && b->state == W_STUNNED) || (kind == C_NULL && b->state == N_FALLEN); }
static bool boss_hit(const struct level *l, struct world *w, int how, int32_t r)
{
    struct boss *b = &w->b;
    int kind = l->foe[l->boss].kind;
    if (!b->state || b->state >= 98 || how == BY_PULSE || !near_to(b->x - w->x, 0, b->z - w->z, r + 2 * P) || ABS(b->y - w->y) > 4 * P)
        return false;
    int a = fatan(w->x - b->x, w->z - b->z);
    if (!boss_open(kind, b)) {
        if (how == BY_SPIN && !w->stun && !w->safe && b->state != H_SHAKE)
            w->vx = 700 * fsin(a) >> 14, w->vz = 700 * fcos(a) >> 14, w->spin = 14, w->stun = 8, w->events |= E_CLANG;
        return false;
    }
    b->hits++;
    w->events |= E_BOSS | E_BONK;
    w->safe = MAX(w->safe, 80);
    w->vx = 800 * fsin(a) >> 14, w->vz = 800 * fcos(a) >> 14, w->vy = 1000, w->ground = 0, w->on = -1, w->spin = 14, w->stun = 14;
    if (b->hits >= boss_lives(kind)) {
        boss_state(b, 98);
        __builtin_memset(w->orb, 0, sizeof w->orb), __builtin_memset(w->ring, 0, sizeof w->ring);
    } else {
        boss_state(b, kind == C_HARVESTER ? H_SHAKE : kind == C_FOREMAN ? M_SHAKE : kind == C_WARDEN ? W_SHAKE : N_SHAKE);
    }
    return true;
}
static void boss_touch(struct world *w, int32_t r, int32_t tall)
{
    if (w->y < w->b.y + tall && w->y + TALL > w->b.y && near_to(w->x - w->b.x, 0, w->z - w->b.z, r + RAD))
        hurt(w, w->b.x, w->b.z);
}
static void boss_step(const struct level *l, struct world *w)
{
    const struct foedef *d = &l->foe[l->boss];
    struct boss *b = &w->b;
    int kind = d->kind, more = b->hits;
    if (!b->state) {
        if (w->at >= l->npath - 1 && w->ground && near_to(w->x - d->x, 0, w->z - d->z, ARENA + 3 * P))
            boss_state(b, 1), w->boss_on = 1, w->events |= E_ROAR;
        return;
    }
    b->t++;
    if (b->state == 98) {
        if (b->t % 9 == 0) w->events |= E_BREAK, w->hitby = 255;
        if (b->t > 150) boss_state(b, 99), w->events |= E_BOOM, w->boss_on = 0;
        return;
    }
    if (b->state == 99)
        return;
    int to = fatan(w->x - b->x, w->z - b->z);
    switch (kind) {
    case C_HARVESTER:
        if (b->state == H_AIM) {
            b->yaw = (int16_t)(b->yaw + MAX(-1100, MIN(1100, turn_to((uint16_t)b->yaw, to))));
            if (more && b->t % (34 - more * 7) == 0)            /* bales */
                shoot(w, b->x, b->y + 4 * P, b->z, (w->x - b->x) / 62, 930, (w->z - b->z) / 62, 1);
            if (b->t > 110 - more * 20) {
                int v = 760 + more * 110;
                b->vx = v * fsin(to) >> 14, b->vz = v * fcos(to) >> 14, b->yaw = (int16_t)to;
                boss_state(b, H_CHARGE), w->events |= E_ROAR;
            }
            boss_touch(w, 2 * P, 4 * P);
        } else if (b->state == H_CHARGE) {
            int go = MIN(256, 40 + b->t * 12);  /* it takes some shifting */
            b->x += b->vx * go / 256, b->z += b->vz * go / 256;
            boss_touch(w, 2 * P, 4 * P);
            if (!near_to(b->x - d->x, 0, b->z - d->z, ARENA - 2 * P) && ((int64_t)b->vx * (b->x - d->x) + (int64_t)b->vz * (b->z - d->z)) > 0)
                boss_state(b, H_STUCK), w->events |= E_CLANG;
        } else if (b->state == H_STUCK) {
            if (b->t > 190 - more * 20) boss_state(b, H_AIM);
        } else if (b->t > 70) {
            boss_state(b, H_AIM);
        }
        break;
    case C_FOREMAN:                             /* x, y, z is where his fist is */
        if (b->state == M_LIFT) {
            int32_t up = d->y + 9 * P;
            b->y = toward(b->y, up, MIN(900, 60 + b->t * 45));
            int v = 430 + more * 60;
            b->x = toward(b->x, w->x, v), b->z = toward(b->z, w->z, v);
            if (!near_to(b->x - d->x, 0, b->z - d->z, ARENA)) b->x = toward(b->x, d->x, v * 2), b->z = toward(b->z, d->z, v * 2);
            if (b->t > 80 - more * 9 && b->y == up) boss_state(b, M_DROP);
        } else if (b->state == M_DROP) {
            if (b->t > 14) b->y = toward(b->y, d->y, MIN(4200, (b->t - 14) * 600));
            if (b->t > 14) boss_touch(w, 2 * P, 3 * P);
            if (b->y == d->y) {
                shock(w, b->x, b->y, b->z), w->events |= E_STAMP;
                b->n++;
                boss_state(b, b->n % (more > 1 ? 3 : 2) == 0 ? M_DOWN : M_SHAKE);       /* every second or third time it sticks */
            }
        } else if (b->state == M_DOWN) {
            if (b->t > 170) boss_state(b, M_LIFT);
        } else if (b->t > 34) {
            boss_state(b, M_LIFT);
        }
        break;
    case C_WARDEN: {
        int r = 8 * P;
        if (b->state == W_ROUND) {
            b->n = (int16_t)(b->n + 150 + more * 45);
            int a = (uint16_t)b->n;
            int32_t x = d->x + (int32_t)((int64_t)r * fsin(a) >> 14), z = d->z + (int32_t)((int64_t)r * fcos(a) >> 14);
            b->x = toward(b->x, x, 1200), b->z = toward(b->z, z, 1200), b->y = toward(b->y, d->y + (fsin(a * 3) * P >> 14) + P, 300);
            b->yaw = (int16_t)(a + 16384);
            boss_touch(w, P * 5 / 4, 3 * P);
            if (b->t % (100 - more * 22) == 0) shoot_at(w, b->x, b->y + 2 * P, b->z, 560, 0, 0);
            if (more == 2 && b->t % 156 == 0) shoot_at(w, b->x, b->y + 2 * P, b->z, 470, 5000, 0), shoot_at(w, b->x, b->y + 2 * P, b->z, 470, -5000, 0);
            if (w->since[0]) {
                boss_state(b, W_STUNNED), w->events |= E_CLANG | E_ROAR;
                for (int i = 0; i < l->ndev; i++) if (!l->dev[i].chan) w->lit[i] = 0;
            }
        } else if (b->state == W_STUNNED) {
            if (b->y > d->y && (b->y = toward(b->y, d->y, b->t * 110)) == d->y) w->events |= E_STAMP;
            if (b->t > 330) boss_state(b, W_ROUND);
        } else if (b->t > 60) {
            boss_state(b, W_ROUND);
        }
        break;
    }
    case C_NULL: {
        int32_t up = d->y + 7 * P;
        if (b->state == N_FLOAT) {
            b->n = (int16_t)(b->n + 60 + more * 20);
            int a = (uint16_t)b->n;
            int32_t r = more * 3 * P / 2, x = d->x + (int32_t)((int64_t)r * fsin(a) >> 14), z = d->z + (int32_t)((int64_t)r * fcos(a) >> 14);
            b->x = toward(b->x, x, 500), b->z = toward(b->z, z, 500), b->y = toward(b->y, up, 400), b->yaw = (int16_t)to;
            int beat = 250 - more * 26, k = b->t % beat;
            if (k == 60)
                for (int i = -(1 + more / 2); i <= 1 + more / 2; i++) shoot_at(w, b->x, b->y + 2 * P, b->z, 540 + more * 40, i * 4200, 0);
            if (more >= 1 && k == 110) shock(w, b->x, d->y, b->z), w->events |= E_STAMP;
            if (more >= 3 && k == 132) shock(w, b->x, d->y, b->z), w->events |= E_STAMP;
            if (k == 180 - more * 14) shoot_at(w, b->x, b->y + 2 * P, b->z, 300, 0, 2);         /* the one that can be sent back */
            for (int i = 0; i < MAX_ORB; i++)
                if (w->orb[i].t && w->orb[i].kind == 3 && near_to(w->orb[i].x - b->x, w->orb[i].y - b->y - 2 * P, w->orb[i].z - b->z, 2 * P)) {
                    w->orb[i].t = 0;
                    boss_state(b, N_FALLEN), w->events |= E_CLANG | E_ROAR;
                }
        } else if (b->state == N_FALLEN) {
            if (b->y > d->y && (b->y = toward(b->y, d->y, b->t * 110)) == d->y) w->events |= E_STAMP;       /* like the lump it is */
            if (b->t > 300) boss_state(b, N_FLOAT);
        } else if (b->t > 80) {
            boss_state(b, N_FLOAT);
        }
        break;
    }
    }
}
