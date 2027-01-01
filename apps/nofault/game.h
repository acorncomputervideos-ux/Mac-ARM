/* No Fault Found: the shop, the four weeks and the faults (original). No
 * pictures here; screens.h shows it, and the tests play it without any. */

enum { OPEN = 540, SHUT = 1050, LATE = 1200, DAYS = 20, JOBS = 4, VISITS = 8 };    /* minutes of the day */
enum { SO_KEY = 1, SO_MOVE, SO_BELL, SO_RING, SO_BEEP, SO_BLAT, SO_ZAP, SO_BANG, SO_FIXED, SO_TILL, SO_MIAOW, SO_CRUNCH, SO_BRUSH, SO_SOLDER, SO_DRIVE, SO_CROSS, SO_TICK, SOUNDS = SO_TICK };
struct job { uint8_t who, mach, n, f[2], mended, lid, power, day, seed, said, spent, seen; uint16_t known; };  /* who 255: nobody; spent: on parts; known: looked at */
struct tally { uint16_t mended, lost, honest, caught, zaps, lunches, took; };
static struct game {
    uint32_t magic, seed;
    int32_t cash, rep, day, now;
    uint8_t stock[PARTS], order[PARTS];
    struct job jobs[JOBS], cust;
    int16_t came, due[VISITS], visits, at, ring, called, bench;
    int32_t in, out;                            /* today's */
    struct tally all;
    uint8_t calls[16], indigo, brad;
} Y;
static struct prefs { uint32_t magic; uint8_t no_music, no_sound, no_fuzz, half; int32_t best, ends; struct game kept; } prefs;
#define NF_MAGIC 0x4e464632u

static void play_sound(int id);
static int dice(int n) { Y.seed = Y.seed * 1103515245u + 12345u; return (int)((Y.seed >> 12) % (uint32_t)MAX(1, n)); }
static bool on_bench(int mach, int part) { return part >= PARTS || machines[mach].has >> part & 1; }
static bool mended(const struct job *j) { return j->mended == (1 << j->n) - 1; }
static int sign_of(const struct job *j)         /* the loudest of what is still wrong */
{
    int s = SY_FINE;
    for (int i = 0; i < j->n; i++)
        if (!(j->mended >> i & 1))
            s = MAX(s, faults[j->f[i]].sign);
    return s;
}
static int fault_at(const struct job *j, int part)      /* which of them is here, or -1 */
{
    for (int i = 0; i < j->n; i++)
        if (!(j->mended >> i & 1) && faults[j->f[i]].part == part && j->f[i] != N_USER)
            return i;
    return -1;
}
static bool nothing_wrong(const struct job *j) { return j->f[0] >= N_PLUG; }

static void make_job(struct job *j, int who, int mach, int f0, int f1)
{
    memset(j, 0, sizeof *j);
    j->who = (uint8_t)who, j->mach = (uint8_t)mach, j->day = (uint8_t)Y.day, j->seed = (uint8_t)dice(256), j->said = (uint8_t)dice(3);
    j->f[0] = (uint8_t)f0, j->f[1] = (uint8_t)f1, j->n = f1 ? 2 : 1;
}
static int any_fault(int mach, int not_part, bool easy)
{
    for (;;) {
        int f = 1 + dice(FAULTS - 1 - (easy ? 0 : 3));
        if (faults[f].from <= Y.day && faults[f].part != not_part && on_bench(mach, faults[f].part))
            return f;
    }
}
static void next_visitor(struct job *j)
{
    static const uint8_t likes[11] = { M_LEDGER, M_MERCAT, M_HADDOCK, M_HADDOCK, M_KELSO, M_THISTLE, M_TOURIST, M_LEDGER, M_SCRIVENER, M_MERCAT, M_THISTLE };
    if (Y.day == 19 && !Y.indigo) {
        make_job(j, W_STRANGER, M_INDIGO, F_ROMLOOSE, F_RAM);
        return;
    }
    if (Y.day == 8 && Y.came <= 3) {
        static const uint8_t lunchtime[3] = { F_TEA, F_RIBBON, F_ROMLOOSE };
        make_job(j, W_TEACHER, M_KELSO, lunchtime[Y.came - 1], 0);
        return;
    }
    int who, mach;
    do
        who = dice(W_RIVAL);
    while (who == Y.cust.who || (Y.day < 3 && who == W_WIZARD));
    do
        mach = dice(5) < 2 ? likes[who] : dice(M_INDIGO);
    while (machines[mach].from > Y.day);
    if (Y.day == 1 && Y.came == 1) {            /* the first is always kind */
        make_job(j, W_GRANNY, M_HADDOCK, F_RIBBON, 0);
        return;
    }
    int f = Y.day == 1 && Y.came == 3 ? N_PLUG : any_fault(mach, -1, true);
    make_job(j, who, mach, f, f < N_PLUG && Y.day > 9 && dice(100) < 20 + Y.day ? any_fault(mach, faults[f].part, false) : 0);
}
static bool somebody(void) { return Y.cust.who != 255; }
static int waiting(void) { int n = 0; for (int i = 0; i < JOBS; i++) n += Y.jobs[i].who != 255; return n; }
static void regard(int by) { Y.rep = MAX(0, MIN(100, Y.rep + by)); }

static char news[160];                          /* something that happened while you were busy */
static void tell(const char *s) { SPRINT(news, "%s", s); }
static void comes_in(void)
{
    while (!somebody() && Y.came < Y.visits && Y.due[Y.came] <= Y.now && Y.now < SHUT) {
        Y.came++;
        next_visitor(&Y.cust);
        Y.at = (int16_t)Y.now;
        play_sound(SO_BELL);
    }
}
static void pass(int minutes)                   /* time goes by; people do too */
{
    Y.now += minutes;
    if (somebody() && Y.now - Y.at > 75 && Y.cust.who != W_STRANGER) {
        SPRINT(news, "%s got tired of waiting, and has gone across the road.", whos[Y.cust.who].name);
        regard(-4), Y.all.lost++;
        Y.cust.who = 255;
    }
    if (Y.ring && Y.now > Y.ring + 25)
        Y.ring = 0, tell("The phone has stopped.");
    if (!Y.ring && Y.called < 2 && Y.now >= (Y.called ? 900 : 660) + (int)(Y.seed >> 9 & 63) && Y.now < SHUT)
        Y.ring = (int16_t)Y.now, Y.called++, play_sound(SO_RING);
    comes_in();
}
static void morning(void)
{
    Y.now = OPEN, Y.came = 0, Y.ring = 0, Y.called = 0, Y.in = Y.out = 0, Y.cust.who = 255, news[0] = 0;
    for (int i = 0; i < PARTS; i++)
        Y.stock[i] += Y.order[i], Y.order[i] = 0;
    Y.visits = (int16_t)MIN(VISITS, 3 + Y.rep / 34 + Y.day / 8);
    if (Y.day == 1)
        Y.visits = 3;
    int gap = (SHUT - 90 - OPEN) / Y.visits;
    for (int i = 0; i < Y.visits; i++)
        Y.due[i] = (int16_t)(OPEN + i * gap + (i ? dice(gap / 2) : 0));
    for (int i = 0; i < JOBS; i++) {            /* promised for yesterday, and the day before that */
        struct job *j = &Y.jobs[i];
        if (j->who != 255 && Y.day - j->day >= 3) {
            SPRINT(news, "%s came for the %s, and took it away.", whos[j->who].name, machines[j->mach].name);
            regard(-7), Y.all.lost++, j->who = 255;
        }
    }
}
static void new_game(uint32_t seed)
{
    memset(&Y, 0, sizeof Y);
    Y.magic = NF_MAGIC, Y.seed = seed, Y.cash = 90, Y.rep = 40, Y.day = 1, Y.cust.who = 255;
    for (int i = 0; i < JOBS; i++)
        Y.jobs[i].who = 255;
    static const uint8_t first[PARTS] = { 3, 0, 2, 0, 1, 1, 0, 1, 1, 0, 0, 0 };
    memcpy(Y.stock, first, sizeof first);
    morning(), comes_in();
}
static int rent(void) { return Y.day % 5 ? 0 : 45 + Y.day * 3; }

/* ---- the counter ---- */
static bool take_in(void)
{
    for (int i = 0; i < JOBS; i++)
        if (Y.jobs[i].who == 255) {
            Y.jobs[i] = Y.cust, Y.cust.who = 255, Y.bench = (int16_t)i;
            Y.indigo |= Y.jobs[i].mach == M_INDIGO;
            pass(5);
            return true;
        }
    return false;
}
static void send_away(void) { Y.cust.who = 255, regard(-1), pass(5); }

/* ---- the bench: what was done, in words; *s the noise it makes ---- */
static int zapped;
static bool live(const struct job *j) { int s = sign_of(j); return j->power && s != SY_DEAD && s != SY_POP; }
static const char *bench(struct job *j, int part, int tool, int *s)
{
    static char say[200];
    int i = fault_at(j, part);
    const struct fault *f = i < 0 ? 0 : &faults[j->f[i]];
    *s = SO_KEY;
    if (part < PARTS && tool != T_METER && tool != T_LOOK && live(j)) {
        j->power = 0, *s = SO_ZAP, Y.all.zaps++, zapped = 30;
        pass(30);
        return zaps[Y.all.zaps % 3];
    }
    if (tool == T_LOOK) {
        pass(5), j->known |= (uint16_t)(1u << part);
        return f ? f->look : part == P_PLUG || part == P_KNOB || part == P_KEYS || parts[part].fine ? parts[part].fine : "";
    }
    if (tool == T_METER) {
        bool cold = part == P_FUSE || part == P_BATTERY || part == P_KEYB || part >= PARTS;
        *s = SO_TICK;
        if (!cold && !j->power) {
            pass(2);
            return "No power, no volts. Switch it on first, and then keep your fingers out.";
        }
        pass(10), j->known |= (uint16_t)(1u << part);
        if (!cold && !f && !live(j))
            return "Nothing is reaching it. The trouble's further up.";
        if (f || cold || part != P_PSU)
            return f ? f->meter : parts[part].reads;
        return parts[part].reads;
    }
    if (tool == T_PRESS || tool == T_CLEAN) {
        bool right = f && f->tool == tool;
        pass(tool == T_PRESS ? 5 : right ? 20 : 10);
        *s = right ? tool == T_PRESS ? SO_CRUNCH : SO_BRUSH : tool == T_PRESS ? SO_KEY : SO_BRUSH;
        if (right) {
            j->mended |= (uint8_t)(1 << i);
            Y.all.lunches += j->f[i] == F_LUNCH;
            return f->done;
        }
        return f ? tool == T_PRESS ? "You lean on it. It doesn't help, but you feel better." : "It's cleaner. It's no better." : tool == T_PRESS ? "It was home already." : "Very nice. It wasn't dirty.";
    }
    if (part >= PARTS || !Y.stock[part]) {
        *s = SO_BLAT;
        if (part < PARTS)
            return 0;                           /* none on the shelf */
        return "There's no swapping that.";
    }
    *s = SO_SOLDER, pass(25);
    if (!f) {
        SPRINT(say, "There was nothing wrong with the old one. You put the new one back in its box.");
        return say;
    }
    Y.stock[part]--, j->spent = (uint8_t)MIN(250, j->spent + parts[part].price), j->mended |= (uint8_t)(1 << i);
    if (f->tool == T_SWAP)
        return f->done;
    SPRINT(say, "New %s in. The old one only wanted %s, but never mind.", parts[part].name, f->tool == T_PRESS ? "a push" : "a clean");
    return say;
}

/* ---- the bill ---- */
static int fair_bill(const struct job *j) { return nothing_wrong(j) ? 5 : machines[j->mach].rate + 6 * j->n + j->spent * 3 / 2; }
static int bill(struct job *j, int which, bool *found_out)      /* 0 fair, 1 cheeky, 2 kind; what is paid */
{
    bool none = nothing_wrong(j);
    int due = fair_bill(j);
    *found_out = false;
    if (which == 1) {
        *found_out = dice(100) < (none ? 50 : 35);
        regard(*found_out ? -9 : -1), Y.all.caught += *found_out;
        due = *found_out ? none ? 0 : due : none ? 25 : due * 17 / 10;
    } else if (which == 2) {
        due = none ? 0 : j->spent;
        regard(none ? 7 : 8), Y.all.honest += none;
    } else {
        regard(none ? 2 : 5);
    }
    Y.cash += due, Y.in += due, Y.all.took = (uint16_t)MIN(65535, Y.all.took + due), Y.all.mended++;
    if (j->mach == M_INDIGO)
        Y.indigo = 2;
    j->who = 255;
    pass(5);
    return due;
}
static void botched(struct job *j)
{
    regard(-10), Y.all.lost++;
    j->who = 255;
    pass(10);
}
static bool buy(int part, bool now)             /* tomorrow's van; or across the road, for double */
{
    int cost = parts[part].price * (now ? 2 : 1);
    if (Y.cash < cost || Y.order[part] + Y.stock[part] > 8)
        return false;
    Y.cash -= cost, Y.out += cost;
    if (now)
        Y.stock[part]++, pass(20);
    else
        Y.order[part]++;
    return true;
}
enum { END_NONE, END_BROKE, END_POOR, END_FAIR, END_GOOD };
static int evening(void)                        /* the day is done: how it stands */
{
    Y.cash -= rent(), Y.out += rent();
    if (somebody())
        Y.cust.who = 255;
    if (Y.cash < 0)
        return END_BROKE;
    if (Y.day == DAYS)
        return Y.indigo == 2 && Y.rep >= 55 ? END_GOOD : Y.rep >= 35 ? END_FAIR : END_POOR;
    return END_NONE;
}
static const char *rank(int rep) { return rep >= 90 ? "Legend" : rep >= 70 ? "Trusted" : rep >= 50 ? "Well liked" : rep >= 30 ? "All right" : rep >= 12 ? "Talked about" : "Crossed the street to avoid"; }
