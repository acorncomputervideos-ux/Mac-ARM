#pragma once
/*
 * The pictures in a Foolscap document (0.98; original code). In the words
 * a picture is one character, FS_PIC, whose place in fs.p says which `use`
 * it is: a picture file, kept as it came (PNG or JPEG), and the size it is
 * shown at. Another size is another use, so that undo works on them as it
 * does on letters. What neither the words nor undo speak of any more is
 * let go when room is needed.
 */
enum { FS_PIC = 1, FS_FILES = 300, FS_USES = 3000 };
static uint8_t *fs_art;                 /* the files, one after another; whoever starts us gives the room */
static int fs_art_cap, fs_art_n, fs_held;       /* held: bytes past the last file, of one that is coming */
static struct fs_file { int at, len, id; int w, h; bool jpeg; } fs_files[FS_FILES];     /* id: 0 is a free place; never the same twice */
static struct fs_use { int16_t file, w, h; } fs_uses[FS_USES];  /* w: 0 is a free place; in points */
static int fs_ids;

static int fs_be(const uint8_t *p, int n)
{
    int v = 0;
    while (n--)
        v = v << 8 | *p++;
    return v;
}
/* Is it a picture file we can keep? And how large. */
static bool fs_is_art(const uint8_t *p, int n, int *w, int *h, bool *jpeg)
{
    *w = *h = 0;
    *jpeg = false;
    if (n > 33 && !memcmp(p, "\x89PNG\r\n\x1a\n", 8) && !memcmp(p + 12, "IHDR", 4)) {
        if (p[16] || p[20])
            return false;
        *w = fs_be(p + 16, 4), *h = fs_be(p + 20, 4);
    } else if (n > 10 && p[0] == 0xff && p[1] == 0xd8) {
        *jpeg = true;
        for (int i = 2; i + 9 < n;) {
            if (p[i] != 0xff) {
                i++;
                continue;
            }
            int m = p[i + 1];
            if (m == 0xff || m == 0 || (m >= 0xd0 && m <= 0xd9)) {
                i += m == 0xff ? 1 : 2;
                continue;
            }
            if (m >= 0xc0 && m <= 0xcf && m != 0xc4 && m != 0xc8 && m != 0xcc) {
                *h = fs_be(p + i + 5, 2), *w = fs_be(p + i + 7, 2);
                break;
            }
            i += 2 + MAX(fs_be(p + i + 2, 2), 2);
        }
    }
    return *w > 0 && *h > 0 && *w <= 20000 && *h <= 20000;
}
static const struct fs_use *fs_use_at(int i)            /* of character i; NULL: none, or not known */
{
    int u = fs.t[i] == FS_PIC ? fs.p[i] : FS_USES;
    return u < FS_USES && fs_uses[u].w ? &fs_uses[u] : NULL;
}
static void fs_mark(uint8_t *seen, int u)
{
    if (u < FS_USES)
        seen[u] = 1;
}
static void fs_tidy(int keep)           /* lets go of what is not wanted; file `keep` (or -1) stays */
{
    static uint8_t seen[FS_USES];
    memset(seen, 0, sizeof seen);
    for (int i = 0; i < fs.n; i++)
        if (fs.t[i] == FS_PIC)
            fs_mark(seen, fs.p[i]);
    for (int i = 0; i < fs_spare.n; i++)
        if (fs_spare.t[i] == FS_PIC)
            fs_mark(seen, fs_spare.p[i]);
    for (int i = 0, n = fs_used(); i + 5 <= n; i += 5)
        if (fs_pool[i] == FS_PIC)
            fs_mark(seen, fs_pool[i + 3] | fs_pool[i + 4] << 8);
    bool wanted[FS_FILES] = { false };
    for (int u = 0; u < FS_USES; u++)
        if (!seen[u])
            fs_uses[u].w = 0;
        else if (fs_uses[u].w)
            wanted[fs_uses[u].file] = true;
    if (keep >= 0)
        wanted[keep] = true;
    int to = 0;
    for (int from = 0; from < fs_art_n;) {      /* in the order they lie in */
        int k = 0;
        while (k < FS_FILES && !(fs_files[k].id && fs_files[k].at == from))
            k++;
        if (k == FS_FILES)
            break;
        int len = fs_files[k].len;
        if (wanted[k]) {
            memmove(fs_art + to, fs_art + from, (size_t)len);
            fs_files[k].at = to;
            to += len;
        } else {
            fs_files[k].id = 0;
        }
        from += len;
    }
    if (fs_held)
        memmove(fs_art + to, fs_art + fs_art_n, (size_t)fs_held);
    fs_art_n = to;
}
/* A file comes a piece at a time; false: there is no room for it. */
static bool fs_hold(const void *p, int n)
{
    if (n > fs_art_cap - fs_art_n - fs_held)
        fs_tidy(-1);
    if (n > fs_art_cap - fs_art_n - fs_held)
        return false;
    memcpy(fs_art + fs_art_n + fs_held, p, (size_t)n);
    fs_held += n;
    return true;
}
static int fs_keep(void)                /* all of it has come: its place in fs_files, or -1 if it can't be kept */
{
    uint8_t *p = fs_art + fs_art_n;
    int n = fs_held, w, h, k;
    bool jpeg;
    if (!n || !fs_is_art(p, n, &w, &h, &jpeg)) {
        fs_held = 0;
        return -1;
    }
    for (k = 0; k < FS_FILES; k++)      /* the same picture again takes no more room */
        if (fs_files[k].id && fs_files[k].len == n && !memcmp(fs_art + fs_files[k].at, p, (size_t)n)) {
            fs_held = 0;
            return k;
        }
    for (int pass = 0; pass < 2; pass++) {
        for (k = 0; k < FS_FILES && fs_files[k].id; k++)
            ;
        if (k < FS_FILES)
            break;
        fs_tidy(-1);
    }
    fs_held = 0;
    if (k == FS_FILES)
        return -1;
    fs_files[k] = (struct fs_file){ fs_art_n, n, ++fs_ids, w, h, jpeg };
    fs_art_n += n;
    return k;
}
static int fs_use(int file, int w, int h)       /* what goes in fs.p, or -1 */
{
    w = MIN(MAX(w, 4), 4000), h = MIN(MAX(h, 4), 4000);
    for (int pass = 0; pass < 2; pass++) {
        int nook = -1;
        for (int u = 0; u < FS_USES; u++) {
            if (!fs_uses[u].w)
                nook = nook < 0 ? u : nook;
            else if (fs_uses[u].file == file && fs_uses[u].w == w && fs_uses[u].h == h)
                return u;
        }
        if (nook >= 0) {
            fs_uses[nook] = (struct fs_use){ (int16_t)file, (int16_t)w, (int16_t)h };
            return nook;
        }
        fs_tidy(file);
    }
    return -1;
}
