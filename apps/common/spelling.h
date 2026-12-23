#pragma once
/*
 * Spelling in a program's window (0.97; original code): the wavy line under
 * a doubtful word, and the menu that puts it right. Include after app.h.
 */
static void sp_wave(int x0, int x1, int y, int top, int bottom)         /* y: just under the letters; drawn only from top to bottom */
{
    for (int x = MAX(x0, 0); x < x1 && x < cv->w; x++) {
        int v = y + ((x & 3) == 3 ? 1 : x & 3);     /* 0 1 2 1 */
        if (v >= top && v < bottom)
            cv_set(x, v, 0xe02020);
    }
}
enum { SP_NOTHING, SP_CHANGE, SP_LEARNED };
/* The menu for a word, at a point of the window, on its item `pick` (0: none). SP_CHANGE: `out` is to go in its place. */
static int sp_menu(const char *word, int n, int x, int y, int pick, char out[42])
{
    static NFSpellings near;
    uint8_t s[90];
    char t[80], w[42];
    n = MIN(n, 40);
    memcpy(w, word, (size_t)n);
    w[n] = 0;
    NFSpellSuggest(word, (int16_t)n, &near);
    MenuHandle m = NewMenu(220, nf_pstr(s, "x"));
    if (!m)
        return SP_NOTHING;
    int k = MIN((int)near.n, 7), first = MAX(k, 1);
    for (int i = 0; i < k; i++) {
        AppendMenu(m, nf_pstr(s, "x"));
        SetMenuItemText(m, (int16_t)(i + 1), nf_pstr(s, near.word[i]));
        SetItemStyle(m, (int16_t)(i + 1), bold);
    }
    if (!k)
        AppendMenu(m, nf_pstr(s, "(No Suggestions"));
    AppendMenu(m, nf_pstr(s, "(-"));
    ksnprintf(t, sizeof t, "Learn \xd2%s\xd3", w);
    AppendMenu(m, nf_pstr(s, "x"));
    SetMenuItemText(m, (int16_t)(first + 2), nf_pstr(s, t));
    AppendMenu(m, nf_pstr(s, "Leave It for Now"));
    Point p = { (int16_t)y, (int16_t)x };
    SetPort(app_win);
    LocalToGlobal(&p);
    int item = (int)(PopUpMenuSelect(m, p.v, p.h, (int16_t)pick) & 0xffff);
    DisposeMenu(m);
    SetPort(app_win);
    app_dirty = true;
    if (item >= 1 && item <= k) {
        int o = 0;
        bool curly = true;              /* apostrophes: straight if the word had one */
        for (int i = 0; i < n; i++)
            curly &= word[i] != '\'';
        for (const char *q = near.word[item - 1]; *q; q++)
            out[o++] = *q == '\'' && curly ? (char)0xd5 : *q;
        out[o] = 0;
        return SP_CHANGE;
    }
    if (item == first + 2 || item == first + 3) {
        if (NFSpellLearn(word, (int16_t)n, item == first + 2))
            SysBeep(5);
        return SP_LEARNED;
    }
    return SP_NOTHING;
}
