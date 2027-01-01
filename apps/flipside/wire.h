/*
 * Flipside's words on the wire: numbers and strings as Soulseek writes
 * them, MD5 (which its sign-in asks for), and names made safe. Everything
 * read here was written by a stranger. Original code; the protocol's
 * layout is from the notes the Nicotine+ project keeps.
 */
#pragma once

static void *so_alloc(size_t n);
static void so_free(void *p);
static uint32_t so_random(void);

/* ---- reading: never past the end; once it goes wrong it stays wrong ---- */
struct rd { const uint8_t *p; int n; bool bad; };
static const uint8_t *rd_take(struct rd *r, int64_t n)
{
    if (r->bad || n < 0 || n > r->n) {
        r->bad = true;
        r->n = 0;
        return NULL;
    }
    const uint8_t *p = r->p;
    r->p += n;
    r->n -= (int)n;
    return p;
}
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int rd_8(struct rd *r) { const uint8_t *p = rd_take(r, 1); return p ? *p : 0; }
static uint32_t rd_32(struct rd *r) { const uint8_t *p = rd_take(r, 4); return p ? le32(p) : 0; }
static uint32_t rd_most(struct rd *r, uint32_t most) { uint32_t v = rd_32(r); return v < most ? v : most; }   /* (MIN would read it twice) */
static uint64_t rd_64(struct rd *r) { uint64_t a = rd_32(r); return a | (uint64_t)rd_32(r) << 32; }
static const uint8_t *rd_bytes(struct rd *r, int *n)
{
    int64_t k = rd_32(r);
    const uint8_t *p = rd_take(r, k);
    *n = p ? (int)k : 0;
    return p;
}
/* A short string (a name, a reason): one that is too long is wrong. */
static void rd_name(struct rd *r, char *out, int cap)
{
    int n;
    const uint8_t *p = rd_bytes(r, &n);
    if (!p || n >= cap)
        r->bad = true, n = 0;
    for (int i = 0; i < n; i++)
        out[i] = (char)(p[i] < 32 || p[i] == 127 ? '?' : p[i]);
    out[n] = 0;
}

/* ---- writing ---- */
struct wr { uint8_t *b; int n, cap; bool over; };
static void wr_raw(struct wr *w, const void *p, int n)
{
    if (w->over || n < 0 || n > w->cap - w->n) {
        w->over = true;
        return;
    }
    if (n)
        memcpy(w->b + w->n, p, (size_t)n);
    w->n += n;
}
static void wr_8(struct wr *w, int v) { uint8_t b = (uint8_t)v; wr_raw(w, &b, 1); }
static void wr_32(struct wr *w, uint32_t v) { uint8_t b[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) }; wr_raw(w, b, 4); }
static void wr_64(struct wr *w, uint64_t v) { wr_32(w, (uint32_t)v); wr_32(w, (uint32_t)(v >> 32)); }
static void wr_str(struct wr *w, const char *s) { int n = (int)strlen(s); wr_32(w, (uint32_t)n); wr_raw(w, s, n); }

/* ---- MD5 (RFC 1321): the sign-in sends one; it hides nothing ---- */
static void md5(const uint8_t *p, int n, uint8_t out[16])
{
    static const uint32_t k[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
    static const uint8_t turn[16] = { 7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21 };
    uint32_t h[4] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 };
    int all = (n + 8) / 64 * 64 + 64;
    for (int at = 0; at < all; at += 64) {
        uint8_t b[64];
        for (int i = 0; i < 64; i++)
            b[i] = at + i < n ? p[at + i] : at + i == n ? 0x80 : at + i >= all - 8 ? (uint8_t)((uint64_t)n * 8 >> (at + i - all + 8) * 8) : 0;
        uint32_t a = h[0], B = h[1], c = h[2], d = h[3];
        for (int i = 0; i < 64; i++) {
            uint32_t f = i < 16 ? (B & c) | (~B & d) : i < 32 ? (d & B) | (~d & c) : i < 48 ? B ^ c ^ d : c ^ (B | ~d);
            int g = i < 16 ? i : i < 32 ? (5 * i + 1) % 16 : i < 48 ? (3 * i + 5) % 16 : 7 * i % 16, t = turn[i / 16 * 4 + i % 4];
            f += a + k[i] + le32(b + g * 4);
            a = d, d = c, c = B;
            B += f << t | f >> (32 - t);
        }
        h[0] += a, h[1] += B, h[2] += c, h[3] += d;
    }
    for (int i = 0; i < 16; i++)
        out[i] = (uint8_t)(h[i / 4] >> i % 4 * 8);
}

/* ---- names ---- */
static int u8_len(const uint8_t *s, int n)      /* bytes of the letter here; 0: it isn't UTF-8 */
{
    int c = n > 0 ? s[0] : 0, len = c < 0x80 ? 1 : c >= 0xc2 && c < 0xe0 ? 2 : c >= 0xe0 && c < 0xf0 ? 3 : c >= 0xf0 && c < 0xf5 ? 4 : 0;
    if (len > n)
        return 0;
    for (int j = 1; j < len; j++)
        if ((s[j] & 0xc0) != 0x80)
            return 0;
    return len;
}
/* To show: UTF-8 whatever it was (old programs send Latin-1), no controls. */
static void so_show(char *out, int cap, const char *in)
{
    const uint8_t *s = (const uint8_t *)in;
    int n = (int)strlen(in), k = 0;
    for (int i = 0; i < n;) {
        int len = u8_len(s + i, n - i);
        if (k + MAX(len, 2) >= cap)
            break;
        if (!len) {
            out[k++] = (char)(0xc0 | s[i] >> 6);
            out[k++] = (char)(0x80 | (s[i] & 63));
            i++;
            continue;
        }
        for (int j = 0; j < len; j++)
            out[k++] = (char)(s[i + j] < 32 || s[i + j] == 127 ? '?' : s[i + j]);
        i += len;
    }
    out[k] = 0;
}
/* One part of a path for the card. It can't climb out of its folder, hide,
 * or be a name the card won't take; a long one keeps its ending. */
static void so_safe(char *out, int cap, const char *in, int n)
{
    const uint8_t *s = (const uint8_t *)in;
    int k = 0, dot = -1, most = cap - 1;
    for (int i = 0; i < n; i++)
        if (s[i] == '.' && n - i <= 12)
            dot = i;
    int ext = dot > 0 ? n - dot : 0;
    for (int i = 0; i < n;) {
        if (ext && i < dot && k + ext + 4 > most)
            i = dot;
        int len = u8_len(s + i, n - i), c = s[i];
        if (k + MAX(len, 2) > most)
            break;
        if (len == 2 || len == 3) {
            for (int j = 0; j < len; j++)
                out[k++] = (char)s[i + j];
        } else if (!len && c >= 0xa0) {
            out[k++] = (char)(0xc0 | c >> 6);
            out[k++] = (char)(0x80 | (c & 63));
        } else {
            bool ok = len == 1 && c >= 32 && c < 127 && c != '/' && c != '\\' && c != ':' && c != '*' && c != '?' && c != '"' && c != '<' && c != '>' && c != '|';
            if (!k && (c == '.' || c == ' '))
                ok = false;
            out[k++] = (char)(ok ? c : '_');
        }
        i += MAX(len, 1);
    }
    while (k && (out[k - 1] == ' ' || out[k - 1] == '.'))
        k--;
    if (!k)
        out[k++] = '_';
    out[k] = 0;
}
static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static bool same_text(const char *a, const char *b)     /* whatever the case */
{
    while (*a && low(*a) == low(*b))
        a++, b++;
    return low(*a) == low(*b);
}
static bool same_bytes(const char *a, const uint8_t *b, int n) /* a string and so many bytes */
{
    int i = 0;
    while (i < n && a[i] && (uint8_t)a[i] == b[i])
        i++;
    return i == n && !a[i];
}
static bool same_bytes_n(const char *a, const char *b, int n)
{
    int i = 0;
    while (i < n && a[i] && a[i] == b[i])
        i++;
    return i == n;
}
static const char *leaf(const char *path)       /* after the last \ */
{
    const char *l = path;
    for (; *path; path++)
        if (*path == '\\' || *path == '/')
            l = path + 1;
    return l;
}
static const char *ending(const char *name)     /* "mp3", or "" */
{
    const char *e = "";
    for (; *name; name++)
        if (*name == '.')
            e = name + 1;
    return e;
}
/* What a file is by its name... */
enum { KIND_OTHER, KIND_MP3, KIND_FLAC, KIND_OGG, KIND_WAV, KIND_M4A, KIND_AIFF, KIND_PICTURE, KIND_TEXT, KIND_PROGRAM };
static int kind_of(const char *path)
{
    static const struct { char e[6]; uint8_t k; } t[] = { { "mp3", KIND_MP3 }, { "flac", KIND_FLAC }, { "ogg", KIND_OGG }, { "opus", KIND_OGG }, { "oga", KIND_OGG }, { "wav", KIND_WAV }, { "m4a", KIND_M4A },
        { "mp4", KIND_M4A }, { "aif", KIND_AIFF }, { "aiff", KIND_AIFF }, { "jpg", KIND_PICTURE }, { "jpeg", KIND_PICTURE }, { "png", KIND_PICTURE }, { "gif", KIND_PICTURE }, { "webp", KIND_PICTURE }, { "txt", KIND_TEXT }, { "nfo", KIND_TEXT },
        { "cue", KIND_TEXT }, { "log", KIND_TEXT }, { "m3u", KIND_TEXT }, { "exe", KIND_PROGRAM }, { "scr", KIND_PROGRAM }, { "bat", KIND_PROGRAM }, { "cmd", KIND_PROGRAM }, { "com", KIND_PROGRAM }, { "msi", KIND_PROGRAM },
        { "vbs", KIND_PROGRAM }, { "js", KIND_PROGRAM }, { "lnk", KIND_PROGRAM }, { "pif", KIND_PROGRAM }, { "jar", KIND_PROGRAM }, { "ps1", KIND_PROGRAM }, { "elf", KIND_PROGRAM }, { "nfp", KIND_PROGRAM }, { "sh", KIND_PROGRAM } };
    const char *e = ending(leaf(path));
    for (int i = 0; i < (int)(sizeof t / sizeof t[0]); i++)
        if (same_text(e, t[i].e))
            return t[i].k;
    return KIND_OTHER;
}
static bool is_music(int kind) { return kind >= KIND_MP3 && kind <= KIND_AIFF; }
/* ...and whether what is in it says so too. */
static bool looks_right(int kind, const uint8_t *b, int n)
{
    if (n < 12)
        return !is_music(kind);
    switch (kind) {
    case KIND_MP3: {
        int z = 0;                              /* some begin with noughts */
        while (z < n - 2 && !b[z])
            z++;
        return (b[0] == 'I' && b[1] == 'D' && b[2] == '3') || (b[z] == 0xff && (b[z + 1] & 0xe0) == 0xe0) || (b[0] == 'R' && b[1] == 'I' && b[2] == 'F' && b[3] == 'F') ||
               (b[0] == 'A' && b[1] == 'P' && b[2] == 'E');
    }
    case KIND_FLAC: return (b[0] == 'f' && b[1] == 'L' && b[2] == 'a' && b[3] == 'C') || (b[0] == 'I' && b[1] == 'D' && b[2] == '3');
    case KIND_OGG: return b[0] == 'O' && b[1] == 'g' && b[2] == 'g' && b[3] == 'S';
    case KIND_WAV: return b[0] == 'R' && b[1] == 'I' && b[2] == 'F' && (b[3] == 'F' || b[3] == 'X');
    case KIND_M4A: return b[4] == 'f' && b[5] == 't' && b[6] == 'y' && b[7] == 'p';
    case KIND_AIFF: return b[0] == 'F' && b[1] == 'O' && b[2] == 'R' && b[3] == 'M';
    case KIND_PICTURE: return (b[0] == 0xff && b[1] == 0xd8) || (b[0] == 0x89 && b[1] == 'P') || (b[0] == 'G' && b[1] == 'I' && b[2] == 'F');
    }
    return !(b[0] == 'M' && b[1] == 'Z') && !(b[0] == 0x7f && b[1] == 'E' && b[2] == 'L' && b[3] == 'F');
}
