#pragma once
/*
 * What Engaged Tone looks like (1.1; original): the dialler, as such windows
 * were in the days of System 7 and Mac OS 8, the browser at the other end of
 * it, and the telephone bill. web.h has the rules.
 */
enum { DIAL_W = 456, DIAL_H = 446, FACE = 0xdddddd };
enum { F_NAME, F_PASS, F_NUMBER, FIELDS };
enum { BT_CONNECT = 1, BT_BROWSE, BT_PLEAD, BT_ALLRIGHT, BT_AGAIN, BT_REDIAL, BT_SPEAKER };
static int focus = -1;                  /* the field being typed in */
static struct app_field fields[FIELDS];
static char pass_dots[20];

static const struct { int16_t font, size, face; } styles[T_STYLES] = { { 20, 16, 0 }, { 20, 28, 1 }, { kFontSans, 12, 0 } };
static void style(int s) { cv_font(styles[s].font, styles[s].size, styles[s].face); }
static int letter_wide(int s, int ch)
{
    static uint8_t w[T_STYLES][256], known[T_STYLES];
    if (!known[s]) {
        style(s);
        for (int c = 32; c < 256; c++) {
            char t[2] = { (char)c, 0 };
            w[s][c] = (uint8_t)cv_width(t);
        }
        known[s] = 1;
    }
    return w[s][ch & 255];
}
static void words(int s, int x, int y, const char *t, uint32_t c) { style(s), cv_text(x, y, t, c); }
static void words_mid(int s, int x, int y, const char *t, uint32_t c) { style(s), cv_centre(x, y, t, c); }
static void bold_words(int x, int y, const char *t, uint32_t c) { cv_font(kFontSans, 12, 1), cv_text(x, y, t, c); }
static void only(int x, int y, int w, int h)            /* nothing is painted outside this */
{
    Rect r = { (int16_t)y, (int16_t)x, (int16_t)(y + h), (int16_t)(x + w) };
    clip(x, y, w, h);
    SetPort(cv->gw), ClipRect(&r);
}
static void all(void) { only(0, 0, cv->w, cv->h); }
static void fill(int x, int y, int w, int h, uint32_t c)
{
    int x0 = MAX(x, clip_x0), y0 = MAX(y, clip_y0), x1 = MIN(x + w, clip_x1), y1 = MIN(y + h, clip_y1);
    if (x1 > x0 && y1 > y0)
        cv_rect(x0, y0, x1 - x0, y1 - y0, c);
}
static void bevel(int x, int y, int w, int h, uint32_t c, bool in)
{
    uint32_t hi = in ? 0x8a8a8a : 0xffffff, lo = in ? 0xffffff : 0x8a8a8a;
    fill(x, y, w, h, c), fill(x, y, w, 1, hi), fill(x, y, 1, h, hi), fill(x, y + h - 1, w, 1, lo), fill(x + w - 1, y, 1, h, lo);
}
static void well(int x, int y, int w, int h, uint32_t c) { bevel(x, y, w, h, 0x303030, true), fill(x + 1, y + 1, w - 2, h - 2, 0x303030), fill(x + 2, y + 2, w - 4, h - 4, c); }
static void group(int x, int y, int w, int h, const char *title)        /* a ruled box with its name in the top edge */
{
    fill(x, y, w, 1, 0x8a8a8a), fill(x, y, 1, h, 0x8a8a8a), fill(x, y + h - 1, w, 1, 0x8a8a8a), fill(x + w - 1, y, 1, h, 0x8a8a8a);
    fill(x + 1, y + 1, w - 2, 1, 0xffffff), fill(x + 1, y + 1, 1, h - 2, 0xffffff), fill(x + 1, y + h, w, 1, 0xffffff), fill(x + w, y + 1, 1, h, 0xffffff);
    cv_font(kFontSans, 12, 1);
    fill(x + 10, y - 2, cv_width(title) + 10, 5, FACE), cv_text(x + 15, y + 5, title, 0x101010);
}
static void knob(int x, int y, int w, int h, const char *s)
{
    bool in = ui.press_x >= x && ui.press_x < x + w && ui.press_y >= y && ui.press_y < y + h;
    cv_box(x, y, w, h, 5, 0x3a3a44, 0x24242c), cv_box(x + 1, y + 1, w - 2, h - 2, 4, in ? 0x8a8a96 : 0xffffff, in ? 0xb0b0ba : 0xb8b8c2);
    cv_box(x + 2, y + 2, w - 4, h - 4, 3, in ? 0x9a9aa6 : 0xf0f0f4, in ? 0xa6a6b0 : 0xd4d4dc), words_mid(T_UI, x + w / 2, y + h / 2 + 4, s, 0x1c1c24);
}
static void popup(int x, int y, int w, const char *s)
{
    cv_box(x, y, w, 20, 4, 0x3a3a44, 0x24242c), cv_box(x + 1, y + 1, w - 2, 18, 3, 0xfafafc, 0xc4c4cc);
    cv_box(x + w - 21, y + 1, 20, 18, 3, 0x9a9ad4, 0x6c6cb4);
    for (int i = 0; i < 4; i++)
        cv_rect(x + w - 12 - i, y + 5 + i, 2 * i + 1, 1, 0x101030), cv_rect(x + w - 12 - i, y + 14 - i, 2 * i + 1, 1, 0x101030);
    words(T_UI, x + 9, y + 14, s, 0x101018);
}

/* ---- pictures off the internet: two dots for one, and in passes, first in lumps ---- */
static bool row_in(int s, int h, int rows)
{
    int e = (h + 7) / 8, q = (h + 3) / 8, u = (h + 1) / 4;
    int k = !(s & 7) ? s / 8 : !(s & 3) ? e + s / 8 : !(s & 1) ? e + q + s / 4 : e + q + u + s / 2;
    return k < rows;
}
static int zoom = 2;
static void picture(int i, int x, int y, int part, int whole)
{
    struct pic p = pic_of(i);
    const int z = zoom;
    int rows = whole ? (int)((int64_t)p.h * part / whole) : p.h;
    for (int r = 0; r < p.h; r++) {
        int from = -1;
        for (int m = 0; m < 4 && from < 0; m++)
            if (row_in(r & ~((1 << m) - 1), p.h, rows))
                from = r & ~((1 << m) - 1);
        if (y + z * r + z - 1 < clip_y0 || y + z * r >= clip_y1)
            continue;
        if (from < 0) {
            bool edge = r == 0 || r == p.h - 1;
            fill(x, y + z * r, z * p.w, z, edge ? 0x808080 : 0xd8d8d8);
            if (!edge)
                fill(x, y + z * r, z, z, 0x808080), fill(x + z * p.w - z, y + z * r, z, z, 0x808080);
            continue;
        }
        for (int q = 0; q < p.w;) {                     /* the same dots in a row go down together */
            int v = p.px[from * p.w + q], n = 1;
            while (q + n < p.w && p.px[from * p.w + q + n] == v)
                n++;
            if (v)
                fill(x + z * q, y + z * r, z * n, z, sm32(p.pal + 4 * v));
            q += n;
        }
    }
}
static void stamp(int i, int x, int y) { picture(i, x, y, 0, 0); }

/* ---- the dialler ---- */
static void little_mac(int x, int y, bool on)
{
    cv_box(x, y, 34, 40, 4, 0x4a4a40, 0x3a3a34), cv_box(x + 1, y + 1, 32, 38, 3, 0xf4f0e0, 0xc8c4b0);
    cv_box(x + 5, y + 5, 24, 19, 3, 0x505048, 0x505048), cv_rect(x + 7, y + 7, 20, 15, on ? 0xc8e0ff : 0x9aa4b0);
    if (on)
        cv_rect(x + 9, y + 9, 16, 2, 0x4060a0), cv_rect(x + 9, y + 13, 11, 1, 0x4060a0), cv_rect(x + 9, y + 16, 14, 1, 0x4060a0), cv_rect(x + 9, y + 19, 8, 1, 0x4060a0);
    cv_rect(x + 18, y + 29, 11, 2, 0x4a4a40), cv_rect(x + 5, y + 33, 4, 2, 0x50a050);
}
static void little_globe(int x, int y, bool on)
{
    int t = on ? (int)(ui.t / 5 % 20) : 6;
    cv_disc(x, y, 20, 0x203050, 0x101830), cv_disc(x, y, 19, on ? 0x70c0ff : 0xb0b8c4, on ? 0x2060c0 : 0x8088a0);
    uint32_t c = on ? 0xd0f0ff : 0xdce0e8;
    cv_stroke(x - 18, y, x + 18, y, 16, c), cv_stroke(x - 15, y - 10, x + 15, y - 10, 14, c), cv_stroke(x - 15, y + 10, x + 15, y + 10, 14, c);
    for (int k = -1; k < 3; k++) {                      /* the meridians go round */
        int a = k * 20 + t, w = (a - 20) * 18 / 20, px = 0, py = 0;
        if (w <= -18 || w >= 18)
            continue;
        for (int i = 0; i <= 8; i++) {
            int qy = -18 + i * 36 / 8, qx = w * cv_sqrt((324 - qy * qy) * 256) / (18 * 16);
            if (i)
                cv_stroke(x + px, y + py, x + qx, y + qy, 14, c);
            px = qx, py = qy;
        }
    }
}
static void status_line(char *t, int cap)
{
    const char *isp = isps[ln.state ? ln.isp : prefs.isp];
    switch (ln.state) {
    case L_TONE: ksnprintf(t, (size_t)cap, "Listening for a dial tone..."); break;
    case L_DIAL: ksnprintf(t, (size_t)cap, "Dialling %s...", ln.number); break;
    case L_BUSY: ksnprintf(t, (size_t)cap, "The line is engaged."); break;
    case L_RING: ksnprintf(t, (size_t)cap, "Ringing %s...", isp); break;
    case L_SCREECH: ksnprintf(t, (size_t)cap, "The modems are saying hello..."); break;
    case L_LOGIN: ksnprintf(t, (size_t)cap, "Checking your name and password..."); break;
    case L_ON: ksnprintf(t, (size_t)cap, "Connected to %s.", isp); break;
    default:
        if (ui.redial) ksnprintf(t, (size_t)cap, "Engaged. Trying again in %d...", ui.redial / 60 + 1);
        else ksnprintf(t, (size_t)cap, ln.dropped ? "You have been cut off." : ln.log_n && ln.log[0][0] == 'T' ? "Type a number to dial." : ln.log_n ? "Engaged. Try again in a moment." : "Not connected.");
    }
}
static void money(char *t, int cap, int p)
{
    if (p < 100) ksnprintf(t, (size_t)cap, "%dp", p);
    else ksnprintf(t, (size_t)cap, "\xa3%d.%02d", p / 100, p % 100);
}
static void meter(int x, int y, const char *name, bool on, unsigned k)  /* a row of little lights */
{
    words(T_UI, x, y + 9, name, 0x101010);
    well(x + 62, y, 118, 13, 0x182018);
    int n = on ? 2 + (int)((ui.t / 4 * k + ui.t / 9) % 11) : 0;
    for (int i = 0; i < 14; i++)
        cv_rect(x + 65 + i * 8, y + 3, 6, 7, i < n ? (i > 10 ? 0xffc040 : 0x50e060) : 0x304030);
}
static void dial_buttons(void)
{
    app_nbuttons = 0;
    if (ui.screen == U_BILL) {
        app_add_button(BT_AGAIN, B_PUSH, DIAL_W / 2 - 60, DIAL_H - 36, 120, 22, "Dial Again");
        return;
    }
    if (ui.screen != U_DIAL)
        return;
    bool busy = ln.state || ui.redial;
    app_add_button(BT_REDIAL, B_CHECK, 102, 174, 160, 18, "Redial if engaged"), app_button(BT_REDIAL)->on = !prefs.no_redial;
    app_add_button(BT_SPEAKER, B_CHECK, 270, 174, 150, 18, "Modem speaker on"), app_button(BT_SPEAKER)->on = !app_mute;
    app_add_button(BT_BROWSE, B_PUSH, 176, DIAL_H - 34, 124, 22, "Open Browser"), app_button(BT_BROWSE)->off = ln.state != L_ON || ln.mum;
    app_add_button(BT_CONNECT, B_PUSH, 316, DIAL_H - 34, 124, 22, ln.state == L_ON ? "Disconnect" : busy ? "Cancel" : "Connect");
    if (ln.mum)
        app_add_button(BT_PLEAD, B_PUSH, 106, 280, 154, 22, "Five More Minutes!"), app_add_button(BT_ALLRIGHT, B_PUSH, 272, 280, 130, 22, "Oh, All Right");
}
static void dial_draw(void)
{
    char t[80];
    const int lx = 96, fx = 102;
    bool talking = ln.state >= L_SCREECH, alive = ln.state != L_IDLE;
    cv_rect(0, 0, DIAL_W, DIAL_H, FACE);
    /* this end, that end, and what goes between */
    little_mac(18, 12, alive), little_globe(DIAL_W - 38, 32, ln.state == L_ON);
    for (int i = 0; i < 24; i++) {
        int k = (int)(ui.t / 4 + (uint32_t)(ln.state == L_RING || !talking ? i : i * 3)) % 6;
        cv_rect(64 + i * 14, 50, 8, 3, !alive ? 0xb0b0b0 : ln.state == L_BUSY ? 0xd04040 : k == 0 ? 0x40a040 : talking && k == 3 ? 0x4060d0 : 0xa8b4a8);
    }
    bold_words(64, 28, "Connect to:", 0x101010), popup(142, 14, 190, isps[prefs.isp]);

    group(14, 72, DIAL_W - 28, 128, "Account");
    static const char *const names[FIELDS] = { "Name:", "Password:", "Number:" };
    for (int i = 0; i < FIELDS; i++) {
        style(T_UI);
        cv_text(lx - cv_width(names[i]), 98 + i * 26, names[i], 0x101010);
        app_field_draw(&fields[i], fx, 84 + i * 26, i == F_NUMBER ? 146 : 200, 20, focus == i && !alive);
    }
    style(T_UI), cv_text(258, 150, "Modem:", 0x101010), popup(308, 136, 122, speeds[prefs.speed].name);

    group(14, 214, DIAL_W - 28, 188, "Status");
    if (ln.mum) {
        zoom = 1, stamp(P_PHONE, 28, 236 + (int)(ui.t / 5 % 2) * 2), zoom = 2;
        bold_words(106, 238, "Somebody has picked up the phone:", 0xa01840);
        words(T_UI, 106, 256, mum_says[ln.mum_say][0], 0x101010), words(T_UI, 106, 271, mum_says[ln.mum_say][1], 0x101010);
    } else {
        status_line(t, sizeof t), bold_words(28, 240, t, 0x101010);
        style(T_UI);
        cv_text(28, 262, "Speed:", 0x101010), cv_text(114, 262, ln.state >= L_LOGIN ? speeds[ln.speed].rate : "-", 0x101010);
        cv_text(28, 280, "Time on line:", 0x101010);
        int s = ln.on / 10;                             /* its minutes are short ones */
        if (ln.state == L_ON) ksnprintf(t, sizeof t, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
        cv_text(114, 280, ln.state == L_ON ? t : "-", 0x101010);
        cv_text(28, 298, "Cost so far:", 0x101010);
        if (ln.state == L_ON) money(t, sizeof t, line_pence());
        cv_text(114, 298, ln.state == L_ON ? t : "-", ln.state == L_ON && line_pence() > 100 ? 0xc02020 : 0x101010);
        bool on = ln.state == L_SCREECH || ln.state == L_LOGIN || (ln.state == L_ON && ui.t / 70 % 3 == 0);
        meter(242, 253, "Send", on, 7), meter(242, 275, "Receive", on, 5);
    }
    well(26, 308, DIAL_W - 52, 84, 0xffffff);
    cv_font(kFontMono, 10, 0);
    for (int i = ln.log_n > 6 ? ln.log_n - 6 : 0, y = 322; i < ln.log_n; i++, y += 12)
        cv_text(34, y, ln.log[i], 0x202020);
    dial_buttons();
    struct app_button *d = app_button(ln.state == L_ON && !ln.mum ? BT_BROWSE : BT_CONNECT);    /* what Return does */
    cv_box(d->x - 4, d->y - 4, d->w + 8, d->h + 8, 8, 0x303038, 0x303038), cv_box(d->x - 2, d->y - 2, d->w + 4, d->h + 4, 6, FACE, FACE);
    app_draw_buttons();
}

/* ---- the browser ---- */
static void field_draw(int x, int y, int w)
{
    char t[FIELD + 2];
    well(x, y, w, 24, 0xffffff);
    put_text(t, sizeof t, ui.field, ui.t / 30 % 2 ? "|" : "");
    words(T_PAGE, x + 6, y + 17, t, 0x101010);
}
static void lines(int x, int y, int w, const char *s, uint32_t c)
{
    style(T_PAGE);
    for (; *s; y += LEAD) {
        char t[180];
        int n = MIN(fits(s, w), 179);
        memcpy(t, s, (size_t)n), t[n] = 0, s += n;
        cv_text(x, y + 14, t, c);
        while (*s == ' ')
            s++;
    }
}
static void row_draw(const struct row *r, int y)
{
    const struct page *p = &pages[ui.page];
    int part = ui.got - r->from, w = PAGE_W, tick = (int)ui.t;
    char t[260];
    if (part <= 0)
        return;
    line_of(r->s, t, sizeof t);
    if (r->kind == '#' && ui.page == PG_HOME && t[0] == 'W')            /* whoever one pays has a page of their own */
        ksnprintf(t, sizeof t, "Welcome to %s", isps[ln.isp]);
    switch (r->kind) {
    case '#': words_mid(T_HEAD, w / 2, y + 30, t, p->ink); break;
    case '=': words_mid(T_PAGE, w / 2, y + 15, t, p->ink); break;
    case '.': words_mid(T_UI, w / 2, y + 15, t, mixed(p->ink, p->paper, 60)); break;
    case '-': fill(20, y + 4, w - 40, 1, 0x808080), fill(20, y + 5, w - 40, 1, 0xffffff); break;
    case ' ': lines(24, y, w - 48, t, p->ink); break;
    case '>': case '*': case '~': {
        uint32_t c = p->paper == 0xf4f0ff || p->paper > 0xc00000 ? 0x0000e0 : 0x70e0ff;
        int n = wide(T_PAGE, t);
        cv_disc(40, y + 10, 3, p->ink, p->ink), words(T_PAGE, 54, y + 15, t, c), fill(54, y + 17, n, 1, c);
        if (r->kind == '*')
            stamp(P_NEW + tick / 16 % 2, 64 + n, y - 1);
        break;
    }
    case '^':
        for (int x = 20; x < w - 48; x += 32)
            stamp(P_FIRE + (tick / 6 + x / 32) % 3, x, y);
        break;
    case '$': {
        const char *a = "You are visitor number";
        ksnprintf(t, sizeof t, "%d", (int)(prefs.visitors + 1000000));
        int n = wide(T_PAGE, a) + 14, x = (w - n - 6 * 18) / 2;
        words(T_PAGE, x, y + 17, a, p->ink);
        for (int k = 1; k < 7; k++) {
            char d[2] = { t[k], 0 };
            fill(x + n + k * 18 - 18, y, 17, 25, 0x101010);
            cv_font(kFontMono, 14, 1), cv_centre(x + n + k * 18 - 9, y + 17, d, 0x60ff60);
        }
        break;
    }
    case '?': field_draw(60, y + 2, 460), knob(540, y + 2, 100, 24, ui.page == PG_GUESTS ? "Sign It" : "Ask"); break;
    case '%': if (ui.answer[0]) lines(60, y, 620, ui.answer, 0x803010); break;
    case '&':
        words(T_PAGE, 24, y + 14, "NICE PAGE!! VISIT MINE!! - Dave", p->ink), words(T_PAGE, 24, y + LEAD + 14, "My mum says hello - a gerbil", p->ink);
        for (int k = 0; k < prefs.nguests; k++) {
            put_text(t, sizeof t, prefs.guest[k], " - you");
            words(T_PAGE, 24, y + (k + 2) * LEAD + 14, t, 0xc02060);
        }
        break;
    case '@': {
        int k = r->arg, f = k == PIC_GERBILS || k == PIC_DIG ? tick / 12 % 2 : k == PIC_GLOBE ? tick / 8 % 6 : 0;
        if (k == PIC_GERBILS) {
            for (int j = 0; j < 9; j++)
                picture(pic_first[k] + (f + j) % 2, 32 + j * 76, y + (f + j) % 2 * -4 + 4, part, r->cost);
        } else {
            picture(pic_first[k] + f, w / 2 - shown(k).w, y, part, r->cost);
        }
        break;
    }
    }
}
static void page_draw(void)
{
    const struct page *p = &pages[ui.page];
    only(0, TOP, PAGE_W, FOOT - TOP);
    fill(0, TOP, PAGE_W, FOOT - TOP, ui.got > 500 || ui.page == PG_CHAT ? p->paper : 0xc0c0c0);
    if (p->tile >= 0 && ui.got > 700)
        for (int y = TOP - ui.scroll % 64; y < FOOT; y += 64)
            for (int x = 0; x < PAGE_W; x += 64)
                stamp(P_TILE + p->tile, x, y);
    if (ui.page == PG_CHAT) {
        for (int i = 0; i < ui.chat_n; i++) {
            int by = ui.chat_by[i], y = TOP + 20 + i * LEAD, x = 12;
            if (by < 5) {
                char n[24];
                ksnprintf(n, sizeof n, "%s:", by < 4 ? chat_who[by] : prefs.name[0] ? prefs.name : "you");
                words(T_PAGE, x, y, n, chat_col[by]), x += wide(T_PAGE, n) + 8;
            }
            words(T_PAGE, x, y, ui.chat[i], by == 5 ? chat_col[5] : 0x202020);
        }
        field_draw(10, FOOT - 32, 616), knob(640, FOOT - 32, 100, 24, "Say It");
    } else {
        for (int i = 0; i < ui.rows; i++) {
            int y = TOP + ui.row[i].y - ui.scroll;
            if (y < FOOT && y + ui.row[i].h > TOP)
                row_draw(&ui.row[i], y);
        }
    }
    all();
    int room = FOOT - TOP;                              /* how far down it is */
    fill(PAGE_W, TOP, 16, room, 0xc4c4cc), fill(PAGE_W, TOP, 1, room, 0x606068);
    if (ui.tall > room && ui.page != PG_CHAT)
        bevel(PAGE_W + 1, TOP + ui.scroll * room / ui.tall, 15, MAX(room * room / ui.tall, 20), 0xa8a8e0, false);
}
static void tool_picture(int k, int x, int y, bool off)         /* 24 x 24 */
{
    uint32_t a = off ? 0xc4c4c8 : k == TB_STOP || k == TB_HANG ? 0xff8070 : k == TB_HOME || k == TB_POST ? 0xffe090 : 0x90c8ff;
    uint32_t b = off ? 0xa8a8b0 : k == TB_STOP || k == TB_HANG ? 0xc02020 : k == TB_HOME || k == TB_POST ? 0xd09020 : 0x2860c0, ink = off ? 0x9a9aa2 : 0x202030;
    static const int8_t arrow[] = { 2, 12, 12, 2, 12, 8, 22, 8, 22, 16, 12, 16, 12, 22 }, house[] = { 1, 12, 12, 2, 23, 12, 20, 12, 20, 22, 4, 22, 4, 12 },
                        stop[] = { 8, 2, 16, 2, 22, 8, 22, 16, 16, 22, 8, 22, 2, 16, 2, 8 }, post[] = { 1, 5, 23, 5, 23, 20, 1, 20 }, phone[] = { 2, 9, 5, 5, 19, 5, 22, 9, 22, 14, 16, 14, 16, 10, 8, 10, 8, 14, 2, 14 };
    static const struct { const int8_t *p; int n; } shapes[TOOLS] = { { arrow, 7 }, { house, 7 }, { 0, 0 }, { stop, 8 }, { post, 4 }, { 0, 0 }, { phone, 10 } };
    if (shapes[k].p) {
        const int8_t *p = shapes[k].p;
        int n = shapes[k].n;
        for (int i = 0; i < n; i++)
            cv_stroke(x + p[2 * i], y + p[2 * i + 1], x + p[2 * ((i + 1) % n)], y + p[2 * ((i + 1) % n) + 1], 40, ink);
        cv_begin();
        for (int i = 0; i < n; i++)
            cv_pt((x + p[2 * i]) * 16, (y + p[2 * i + 1]) * 16);
        cv_close(), cv_fill(a, b);
    }
    switch (k) {
    case TB_HOME: cv_rect(x + 10, y + 15, 5, 7, 0x704010); break;
    case TB_STOP: cv_stroke(x + 8, y + 8, x + 16, y + 16, 44, 0xffffff), cv_stroke(x + 16, y + 8, x + 8, y + 16, 44, 0xffffff); break;
    case TB_POST: cv_stroke(x + 2, y + 6, x + 12, y + 14, 20, ink), cv_stroke(x + 22, y + 6, x + 12, y + 14, 20, ink); break;
    case TB_PPP: cv_box(x + 3, y + 2, 18, 21, 3, 0x4a4a40, 0x3a3a34), cv_box(x + 4, y + 3, 16, 19, 2, 0xf4f0e0, 0xc8c4b0), cv_rect(x + 6, y + 5, 12, 9, 0x6090d0), cv_rect(x + 11, y + 17, 7, 1, 0x4a4a40); break;
    case TB_RELOAD:
        for (int i = 0; i < 12; i++)
            cv_stroke(x + 12 + cv_cos(i * 16) * 8 / 4096, y + 12 + cv_sin(i * 16) * 8 / 4096, x + 12 + cv_cos(i * 16 + 16) * 8 / 4096, y + 12 + cv_sin(i * 16 + 16) * 8 / 4096, 56, b);
        cv_begin(), cv_pt((x + 14) * 16, (y + 5) * 16), cv_pt((x + 24) * 16, (y + 5) * 16), cv_pt((x + 19) * 16, (y + 13) * 16), cv_close(), cv_fill(b, b);
        break;
    }
}
static void web_draw(void)
{
    static const char *const names[TOOLS] = { "Back", "Home", "Reload", "Stop", "Post", "Dialler", "Hang Up" };
    char t[80], m[20];
    all();
    fill(0, 0, WEB_W, TOP, FACE), fill(0, 0, WEB_W, 1, 0xffffff), fill(0, 48, WEB_W, 1, 0xa0a0a0), fill(0, 49, WEB_W, 1, 0xffffff), fill(0, TOP - 1, WEB_W, 1, 0x606068);
    for (int k = 0; k < TOOLS; k++) {
        int x = tool_x(k);
        bool off = (k == TB_BACK && !ui.back_n) || (k == TB_STOP && !loading() && !ui.file), in = !off && ui.press_y >= 0 && ui.press_y < 48 && tool_at(ui.press_x) == k;
        bevel(x, 3, 60, 43, in ? 0xb8b8c0 : 0xe4e4e8, in);
        tool_picture(k, x + 18, 6 + (k == TB_POST && ui.post && ui.t / 14 % 2), off);
        cv_font(kFontSans, 10, 0), cv_centre(x + 30, 42, names[k], off ? 0x9a9aa2 : 0x202028);
    }
    well(WEB_W - 58, 3, 52, 43, 0x101840);              /* it turns while something is on its way */
    little_globe(WEB_W - 32, 24, loading() || ui.file);
    words(T_UI, 10, 68, "Location:", 0x202020), well(70, 53, WEB_W - 84, 21, 0xffffff), words(T_UI, 77, 68, pages[ui.page].url, 0x101010);
    page_draw();
    fill(0, FOOT, WEB_W, WEB_H - FOOT, FACE), fill(0, FOOT, WEB_W, 1, 0x606068), fill(0, FOOT + 1, WEB_W, 1, 0xffffff);
    bool busy = (loading() && !ui.stall) || ui.file;
    for (int i = 0; i < 2; i++)
        bevel(8 + i * 12, FOOT + 7, 9, 9, busy && ui.t * (i ? 7u : 5u) / 16 % 3 == 0 ? (i ? 0x50e060 : 0xff6040) : 0x707070, true);
    if (ui.note_t) put_text(t, 60, ui.note, 0);
    else if (ui.file) put_text(t, 60, "Fetching. Do not breathe", 0);
    else if (!loading()) put_text(t, 60, "Document: Done, somehow", 0);
    else if (ui.stall) put_text(t, 60, "Host contacted. Waiting for a reply...", 0);
    else ksnprintf(t, sizeof t, "%d%% of %dK (at %d.%d K/sec)", ui.got * 100 / ui.all, ui.all / 1000 + 1, speeds[ln.speed].bytes / 1000, speeds[ln.speed].bytes / 100 % 10);
    words(T_UI, 40, FOOT + 16, t, 0x202020);
    if (loading()) {
        well(420, FOOT + 5, 130, 13, 0xffffff);
        fill(422, FOOT + 7, 126 * ui.got / ui.all, 9, 0x5868c0);
    }
    money(m, sizeof m, line_pence());
    ksnprintf(t, sizeof t, "%d min, %s", line_minutes(), m), style(T_UI);
    cv_text(WEB_W - 24 - cv_width(t), FOOT + 16, t, line_pence() > 100 ? 0xc02020 : 0x202020);
    if (ui.file) {                                      /* the famous one */
        static const char *const f[3] = { "GERBILS.ZIP", "SONG.WAV", "FASTER.EXE" };
        static const char *const left[8] = { "6 days left", "4 minutes left", "11 hours left", "2 seconds left", "a fortnight left", "57 minutes left", "back after Easter", "1 minute left" };
        int pc = ui.file_got / 100;
        cv_rect(164, 160, 440, 180, 0x303030), bevel(165, 161, 438, 178, FACE, false);
        ksnprintf(t, sizeof t, "Fetching \"%s\"", f[ui.file - 1]), bold_words(186, 190, t, 0x101010);
        well(186, 208, 396, 16, 0xffffff), fill(188, 210, 392 * pc / 100, 12, 0x7078c8), fill(188, 211, 392 * pc / 100, 4, 0xb0b8f0);
        words(T_UI, 186, 248, pc < 99 ? left[ui.file_left % 8] : "Nearly there! Nearly there!", 0x202020);
        ksnprintf(t, sizeof t, "%d%%", pc), words(T_UI, 552, 248, t, 0x202020), knob(334, 300, 100, 24, "Give Up");
    }
    if (ui.adv) {
        int k = ui.adv - 1, x = ui.adv_x, y = ui.adv_y;
        cv_rect(x - 1, y - 1, 332, 142, 0x202020), bevel(x, y, 330, 140, FACE, false);
        for (int i = 0; i < 6; i++)
            cv_rect(x + 26, y + 4 + i * 2, 300, 1, 0x9a9aa0);
        cv_box(x + 5, y + 3, 14, 14, 1, 0x404048, 0x404048), cv_box(x + 6, y + 4, 12, 12, 1, 0xd0d0d8, 0xf4f4f8);
        cv_font(kFontSans, 12, 1);
        int w = cv_width(adverts[k].title);
        cv_rect(x + 175 - w / 2 - 8, y + 2, w + 16, 16, FACE), cv_centre(x + 175, y + 14, adverts[k].title, 0x101010);
        cv_rect(x + 6, y + 22, 318, 68, ui.t / 12 % 2 ? 0xffff40 : 0xff70c8);
        words_mid(T_PAGE, x + 165, y + 50, adverts[k].a, 0x101010), words_mid(T_PAGE, x + 165, y + 72, adverts[k].b, 0x101010), knob(x + 125, y + 100, 80, 24, "OK");
    }
    if (ln.mum) {
        for (int k = 0; k < 90; k++)
            cv_rect((int)((ui.t / 2 * 7919u + (uint32_t)k * 104729u) % (WEB_W - 18)), TOP + (int)((ui.t / 2 * 6101u + (uint32_t)k * 7907u) % 370u), 18, 3, k & 1 ? 0xffffff : 0x101010);
        cv_rect(120, 150, 528, 160, 0x202020), bevel(121, 151, 526, 158, FACE, false);
        stamp(P_PHONE, 138, 176 + (int)(ui.t / 5 % 2) * 2);
        bold_words(296, 184, "Somebody has picked up the phone:", 0x101010);
        words(T_PAGE, 296, 212, mum_says[ln.mum_say][0], 0xa01840), words(T_PAGE, 296, 234, mum_says[ln.mum_say][1], 0xa01840);
        knob(296, 268, 180, 24, "Five More Minutes!"), knob(490, 268, 130, 24, "Oh, All Right");
        cv_rect(122, 303, 524 * ln.mum_left / 900, 5, 0xd04040);
    }
}

/* ---- the bill ---- */
static void bill_draw(void)
{
    char t[80];
    cv_rect(0, 0, DIAL_W, DIAL_H, FACE);
    cv_rect(33, 17, 392, 382, 0xa0a0a0), cv_rect(30, 14, 392, 382, 0x707070), cv_rect(31, 15, 390, 380, 0xfffdf4);
    cv_rect(31, 15, 390, 44, 0x3058a8), cv_font(20, 24, 1), cv_text(46, 45, "Your Telephone Bill", 0xffffff);
    ksnprintf(t, sizeof t, "Calls to %s", ln.number), bold_words(46, 84, t, 0x303040);
    struct { const char *what; int p; } rows[5] = { { "Getting through", 5 }, { "", ui.bill_min * 4 }, { "Screeching (free, sadly)", 0 }, { "Nan could not get through", 0 }, { "Wear on the sofa cushion", 12 } };
    int total = 0;
    ksnprintf(t, sizeof t, "Time on line, %d minute%s at 4p", ui.bill_min, ui.bill_min == 1 ? "" : "s"), rows[1].what = t;
    for (int i = 0; i < 5; i++) {
        char m[16];
        int y = 112 + i * 24;
        total += rows[i].p, ksnprintf(m, sizeof m, "%d.%02d", rows[i].p / 100, rows[i].p % 100);
        words(T_PAGE, 46, y, rows[i].what, 0x303040), cv_text(406 - cv_width(m), y, m, 0x303040), cv_rect(46, y + 6, 360, 1, 0xd8d8d0);
    }
    bold_words(46, 252, "To pay, by Friday", 0x303040);
    ksnprintf(t, sizeof t, "\xa3%d.%02d", total / 100, total % 100), cv_font(20, 28, 1), cv_text(406 - cv_width(t), 256, t, 0xc02030);
    cv_rect(46, 268, 360, 2, 0x303040);
    ksnprintf(t, sizeof t, "Times somebody picked up the phone: %d", ui.calls), words(T_UI, 46, 294, t, 0x606070);
    ksnprintf(t, sizeof t, "Your worst ever: \xa3%d.%02d", (int)prefs.worst / 100, (int)prefs.worst % 100), words(T_UI, 46, 314, t, 0x606070);
    cv_font(20, 16, 2), cv_centre(226, 360, total > 300 ? "Dad has seen this. Dad is sitting down." : total > 100 ? "Dad has seen this." : "Hide this before Dad gets home.", 0xc02030);
    dial_buttons(), app_draw_buttons();
}
static void game_draw(void)
{
    all();
    if (ui.screen == U_WEB) web_draw();
    else if (ui.screen == U_BILL) bill_draw();
    else dial_draw();
}
