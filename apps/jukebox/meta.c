/*
 * Jukebox - the parts with no Toolbox calls (original code): song tags,
 * playlists and station lists, the station directory's answers, and the
 * metadata Shoutcast-style servers put in their streams. The host test
 * (tests/host/test_jukebox.c) compiles this file as it is; jukebox.c
 * includes it.
 *
 * Written from the formats' descriptions: the ID3v2.2, 2.3 and 2.4 tag
 * specifications (id3.org) and ID3v1; RFC 8259 (JSON); the .pls and
 * .m3u playlist conventions; and the "ICY" metadata convention (a
 * byte count in the icy-metaint header, then after every that many
 * bytes of sound a length byte, times 16, of "StreamTitle='...';").
 *
 * The includer provides the types, memcpy, memset, memcmp, strlen and
 * utf8_to_macroman (src/kernel/macroman.c). Text comes out in Mac Roman,
 * as the Mac's fonts draw it.
 */

#define JB_TITLE 64
#define JB_NAME 48

struct jb_tags {
    char title[JB_TITLE];
    char artist[JB_NAME];
    char album[JB_NAME];
    char genre[24];
    int track, year;
    uint32_t ms;                        /* TLEN, if the tag gives it */
};

/* ---- text ---- */

static int jb_lower(int c)
{
    c &= 0xff;
    if (c >= 'A' && c <= 'Z')
        return c + 32;
    /* Mac Roman's capitals with accents, to their small letters */
    static const uint8_t up[] = { 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0xcb, 0xcc, 0xcd, 0xae, 0xaf, 0xce };
    static const uint8_t lo[] = { 0x8a, 0x8c, 0x8d, 0x8e, 0x96, 0x9a, 0x9f, 0x88, 0x8b, 0x9b, 0xbe, 0xbf, 0xcf };
    for (unsigned i = 0; i < sizeof up; i++)
        if (c == up[i])
            return lo[i];
    return c;
}

/* Does `hay` contain `needle`, letters' case ignored? An empty needle does. */
static bool jb_contains(const char *hay, const char *needle)
{
    size_t n = strlen(needle);
    if (!n)
        return true;
    for (const char *h = hay; *h; h++) {
        size_t i = 0;
        while (i < n && h[i] && jb_lower(h[i]) == jb_lower(needle[i]))
            i++;
        if (i == n)
            return true;
    }
    return false;
}

/* Order for lists: case ignored, a leading "The " passed over, an empty
 * name last. */
static int jb_compare(const char *a, const char *b)
{
    if (!*a || !*b)
        return !*a - !*b;
    for (int k = 0; k < 2; k++) {
        const char **p = k ? &b : &a;
        if (jb_lower((*p)[0]) == 't' && jb_lower((*p)[1]) == 'h' && jb_lower((*p)[2]) == 'e' && (*p)[3] == ' ' && (*p)[4])
            *p += 4;
    }
    for (;; a++, b++) {
        int x = jb_lower(*a), y = jb_lower(*b);
        if (x != y || !x)
            return x - y;
    }
}

static void jb_copy(char *out, int cap, const char *s, int n)
{
    if (n < 0)
        n = (int)strlen(s);
    if (n > cap - 1)
        n = cap - 1;
    memcpy(out, s, (size_t)n);
    out[n] = 0;
}

/* Spaces and control characters off both ends. */
static void jb_trim(char *s)
{
    int n = (int)strlen(s), i = 0;
    while (i < n && (uint8_t)s[i] <= ' ')
        i++;
    while (n > i && (uint8_t)s[n - 1] <= ' ')
        n--;
    memmove(s, s + i, (size_t)(n - i));
    s[n - i] = 0;
}

static int jb_put_utf8(char *o, int at, int cap, uint32_t cp)
{
    if (cp < 0x80) {
        if (at + 1 < cap)
            o[at++] = (char)cp;
    } else if (cp < 0x800) {
        if (at + 2 < cap) {
            o[at++] = (char)(0xc0 | cp >> 6);
            o[at++] = (char)(0x80 | (cp & 0x3f));
        }
    } else if (cp < 0x10000) {
        if (at + 3 < cap) {
            o[at++] = (char)(0xe0 | cp >> 12);
            o[at++] = (char)(0x80 | (cp >> 6 & 0x3f));
            o[at++] = (char)(0x80 | (cp & 0x3f));
        }
    } else if (at + 4 < cap) {
        o[at++] = (char)(0xf0 | cp >> 18);
        o[at++] = (char)(0x80 | (cp >> 12 & 0x3f));
        o[at++] = (char)(0x80 | (cp >> 6 & 0x3f));
        o[at++] = (char)(0x80 | (cp & 0x3f));
    }
    return at;
}

/* ID3 text in encoding `enc` (0 Latin-1, 1 UTF-16 with a byte-order
 * mark, 2 UTF-16 big-endian, 3 UTF-8): its first value, in Mac Roman. */
static void jb_id3_text(int enc, const uint8_t *s, int n, char *out, int cap)
{
    char u[512];
    int k = 0;
    if (enc == 1 || enc == 2) {
        bool le = false;
        int i = 0;
        if (enc == 1 && n >= 2) {
            if (s[0] == 0xff && s[1] == 0xfe)
                le = true, i = 2;
            else if (s[0] == 0xfe && s[1] == 0xff)
                i = 2;
        }
        for (; i + 1 < n; i += 2) {
            uint32_t c = le ? (uint32_t)(s[i] | s[i + 1] << 8) : (uint32_t)(s[i] << 8 | s[i + 1]);
            if (!c)
                break;
            if (c >= 0xd800 && c < 0xdc00 && i + 3 < n) {
                uint32_t d = le ? (uint32_t)(s[i + 2] | s[i + 3] << 8) : (uint32_t)(s[i + 2] << 8 | s[i + 3]);
                if (d >= 0xdc00 && d < 0xe000) {
                    c = 0x10000 + ((c - 0xd800) << 10) + (d - 0xdc00);
                    i += 2;
                }
            }
            k = jb_put_utf8(u, k, (int)sizeof u, c);
        }
    } else {
        for (int i = 0; i < n && s[i]; i++)
            k = enc == 3 ? (k + 1 < (int)sizeof u ? (u[k] = (char)s[i], k + 1) : k)
                         : jb_put_utf8(u, k, (int)sizeof u, s[i]);
    }
    u[k] = 0;
    utf8_to_macroman(u, out, cap);
    jb_trim(out);
}

/* ---- ID3 ---- */

/* The genres of ID3v1 (numbers 0 to 79, as the format defines them). */
static const char *const jb_genres[80] = {
    "Blues", "Classic Rock", "Country", "Dance", "Disco", "Funk", "Grunge", "Hip-Hop", "Jazz", "Metal",
    "New Age", "Oldies", "Other", "Pop", "R&B", "Rap", "Reggae", "Rock", "Techno", "Industrial",
    "Alternative", "Ska", "Death Metal", "Pranks", "Soundtrack", "Euro-Techno", "Ambient", "Trip-Hop", "Vocal",
    "Jazz+Funk", "Fusion", "Trance", "Classical", "Instrumental", "Acid", "House", "Game", "Sound Clip", "Gospel",
    "Noise", "AlternRock", "Bass", "Soul", "Punk", "Space", "Meditative", "Instrumental Pop", "Instrumental Rock",
    "Ethnic", "Gothic", "Darkwave", "Techno-Industrial", "Electronic", "Pop-Folk", "Eurodance", "Dream",
    "Southern Rock", "Comedy", "Cult", "Gangsta", "Top 40", "Christian Rap", "Pop/Funk", "Jungle",
    "Native American", "Cabaret", "New Wave", "Psychadelic", "Rave", "Showtunes", "Trailer", "Lo-Fi", "Tribal",
    "Acid Punk", "Acid Jazz", "Polka", "Retro", "Musical", "Rock & Roll", "Hard Rock",
};

static int jb_atoi(const char *s)
{
    int v = 0;
    while (*s == ' ' || *s == '(')
        s++;
    while (*s >= '0' && *s <= '9' && v < 100000)
        v = v * 10 + (*s++ - '0');
    return v;
}

/* "(17)", "17" or "(17)Rock": the name; anything else as it is. */
static void jb_genre_name(char *g, int cap)
{
    const char *s = g;
    bool paren = *s == '(';
    if (paren)
        s++;
    if (*s < '0' || *s > '9')
        return;
    int v = jb_atoi(s);
    while (*s >= '0' && *s <= '9')
        s++;
    if (paren && *s == ')')
        s++;
    else if (paren || *s)
        return;
    if (*s) {                           /* "(17)Rock": the words after */
        char t[64];
        jb_copy(t, sizeof t, s, -1);
        jb_copy(g, cap, t, -1);
    } else if (v < 80) {
        jb_copy(g, cap, jb_genres[v], -1);
    } else {
        g[0] = 0;
    }
}

static uint32_t jb_syncsafe(const uint8_t *p) { return (uint32_t)(p[0] & 0x7f) << 21 | (p[1] & 0x7f) << 14 | (p[2] & 0x7f) << 7 | (p[3] & 0x7f); }
static uint32_t jb_be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

/* The whole size of the ID3v2 tag starting at h (10 bytes), or 0. */
static uint32_t jb_id3v2_size(const uint8_t *h)
{
    if (memcmp(h, "ID3", 3) || h[3] < 2 || h[3] > 4 || h[3] == 0xff || (h[6] | h[7] | h[8] | h[9]) & 0x80)
        return 0;
    return 10 + jb_syncsafe(h + 6) + (h[3] == 4 && (h[5] & 0x10) ? 10 : 0);
}

/* Undo unsynchronisation (0xFF 0x00 is 0xFF) in place: the new length. */
static int jb_unsync(uint8_t *p, int n)
{
    int o = 0;
    for (int i = 0; i < n; i++) {
        p[o++] = p[i];
        if (p[i] == 0xff && i + 1 < n && p[i + 1] == 0)
            i++;
    }
    return o;
}

static void jb_tag_frame(const char *id, const uint8_t *d, int n, struct jb_tags *t, char *album_artist)
{
    if (n < 2 || id[0] != 'T')
        return;
    char v[96];
    jb_id3_text(d[0], d + 1, n - 1, v, sizeof v);
    if (!v[0])
        return;
    if (!memcmp(id, "TIT2", 4) || !memcmp(id, "TT2", 3))
        jb_copy(t->title, sizeof t->title, v, -1);
    else if (!memcmp(id, "TPE1", 4) || !memcmp(id, "TP1", 3))
        jb_copy(t->artist, sizeof t->artist, v, -1);
    else if (!memcmp(id, "TPE2", 4) || !memcmp(id, "TP2", 3))
        jb_copy(album_artist, JB_NAME, v, -1);
    else if (!memcmp(id, "TALB", 4) || !memcmp(id, "TAL", 3))
        jb_copy(t->album, sizeof t->album, v, -1);
    else if (!memcmp(id, "TRCK", 4) || !memcmp(id, "TRK", 3))
        t->track = jb_atoi(v);
    else if (!memcmp(id, "TYER", 4) || !memcmp(id, "TYE", 3) || !memcmp(id, "TDRC", 4))
        t->year = jb_atoi(v);
    else if (!memcmp(id, "TCON", 4) || !memcmp(id, "TCO", 3)) {
        jb_copy(t->genre, sizeof t->genre, v, -1);
        jb_genre_name(t->genre, sizeof t->genre);
    } else if (!memcmp(id, "TLEN", 4) || !memcmp(id, "TLE", 3))
        t->ms = (uint32_t)jb_atoi(v);
}

/* Read the ID3v2 tag in buf[0..n) (all of it, or as much as was read;
 * the buffer is changed: unsynchronisation is undone in place). Fields
 * it has are set in t; the others are left as they are. */
static void jb_id3v2_parse(uint8_t *buf, int n, struct jb_tags *t)
{
    if (n < 10 || !jb_id3v2_size(buf))
        return;
    int ver = buf[3], flags = buf[5];
    int end = (int)(10 + jb_syncsafe(buf + 6));
    if (end > n)
        end = n;
    int p = 10;
    if (ver < 4 && (flags & 0x80)) {        /* the whole tag unsynchronised (2.2, 2.3) */
        end = 10 + jb_unsync(buf + 10, end - 10);
    }
    if (ver >= 3 && (flags & 0x40) && p + 4 <= end) {   /* an extended header */
        uint32_t x = ver == 3 ? jb_be32(buf + p) + 4 : jb_syncsafe(buf + p);
        if (x > (uint32_t)(end - p))
            return;
        p += (int)x;
    }
    char album_artist[JB_NAME] = "";
    int hl = ver == 2 ? 6 : 10;
    while (p + hl <= end) {
        const uint8_t *h = buf + p;
        if (!h[0])
            break;                          /* padding */
        char id[5] = { (char)h[0], (char)h[1], (char)h[2], ver == 2 ? 0 : (char)h[3], 0 };
        for (int i = 0; i < (ver == 2 ? 3 : 4); i++)
            if (!((id[i] >= 'A' && id[i] <= 'Z') || (id[i] >= '0' && id[i] <= '9')))
                return;                     /* not a frame: the tag is damaged */
        uint32_t size;
        int fflags = 0;
        if (ver == 2) {
            size = (uint32_t)h[3] << 16 | h[4] << 8 | h[5];
        } else {
            fflags = h[8] << 8 | h[9];
            size = jb_be32(h + 4);
            if (ver == 4 && !((h[4] | h[5] | h[6] | h[7]) & 0x80))
                size = jb_syncsafe(h + 4);  /* some taggers wrote 2.4 sizes as plain numbers: those have high bits */
        }
        p += hl;
        if (size > (uint32_t)(end - p))
            break;
        uint8_t *d = buf + p;
        int dn = (int)size;
        p += (int)size;
        bool skip;
        if (ver == 3) {
            skip = fflags & 0x00c0;         /* compressed, encrypted */
            if (fflags & 0x0020)
                d++, dn--;                  /* group */
        } else if (ver == 4) {
            skip = fflags & 0x000c;
            if (fflags & 0x0040)
                d++, dn--;
            if (fflags & 0x0001)
                d += 4, dn -= 4;            /* data length */
            if (dn > 0 && ((fflags & 0x0002) || (flags & 0x80)))
                dn = jb_unsync(d, dn);
        } else {
            skip = false;
        }
        if (!skip && dn > 0)
            jb_tag_frame(id, d, dn, t, album_artist);
    }
    if (!t->artist[0] && album_artist[0])
        jb_copy(t->artist, sizeof t->artist, album_artist, -1);
}

/* An ID3v1 tag (the file's last 128 bytes): fields t lacks are filled
 * from it. false: there is none. */
static bool jb_id3v1_parse(const uint8_t *b, struct jb_tags *t)
{
    if (memcmp(b, "TAG", 3))
        return false;
    char v[64];
    if (!t->title[0])
        jb_id3_text(0, b + 3, 30, t->title, sizeof t->title);
    if (!t->artist[0])
        jb_id3_text(0, b + 33, 30, t->artist, sizeof t->artist);
    if (!t->album[0])
        jb_id3_text(0, b + 63, 30, t->album, sizeof t->album);
    if (!t->year) {
        jb_copy(v, 5, (const char *)b + 93, 4);
        t->year = jb_atoi(v);
    }
    if (!t->track && b[125] == 0 && b[126])
        t->track = b[126];
    if (!t->genre[0] && b[127] < 80)
        jb_copy(t->genre, sizeof t->genre, jb_genres[b[127]], -1);
    return true;
}

/* ---- WAV files (0.99) ----
 * RIFF: chunks, each a name, a length and that many bytes (and one more if
 * that is odd). "fmt " says how the samples are kept, "data" is the
 * samples, "LIST" of kind "INFO" the tags. Whole numbers of 8, 16, 24 or
 * 32 bits are read. */
struct jb_wav { int rate, chans, bytes, block; int32_t data, len; };    /* bytes: to a sample of one channel; data: where they start */
typedef int (*jb_reader)(void *ctx, int32_t at, void *buf, int n);      /* bytes read */
static uint32_t jb_le(const uint8_t *b, int n)
{
    uint32_t v = 0;
    while (n--)
        v = v << 8 | b[n];
    return v;
}
static bool jb_wav_parse(jb_reader rd, void *ctx, int32_t size, struct jb_wav *w, struct jb_tags *t)
{
    uint8_t h[40], v[96];
    memset(w, 0, sizeof *w);
    if (rd(ctx, 0, h, 12) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4))
        return false;
    int32_t at = 12;
    for (int chunks = 0; chunks < 200 && at <= size - 8 && rd(ctx, at, h, 8) == 8; chunks++) {
        uint32_t n = jb_le(h + 4, 4), left = (uint32_t)(size - at - 8);
        bool cut = n > left;
        n = cut ? left : n;
        at += 8;
        if (!memcmp(h, "fmt ", 4) && n >= 16) {
            int got = rd(ctx, at, h, n < 40 ? (int)n : 40);
            int kind = got >= 16 ? (int)jb_le(h, 2) : 0;
            if (kind == 0xfffe && got >= 26)
                kind = (int)jb_le(h + 24, 2);
            uint32_t rate = jb_le(h + 4, 4), bits = jb_le(h + 14, 2);
            w->chans = (int)jb_le(h + 2, 2), w->block = (int)jb_le(h + 12, 2);
            w->rate = rate >= 4000 && rate <= 192000 ? (int)rate : 0;
            w->bytes = (int)(bits + 7) / 8;
            if (kind != 1 || !w->rate || w->bytes < 1 || w->bytes > 4 || w->chans < 1 || w->chans > 8 || w->block != w->chans * w->bytes)
                return false;
        } else if (!memcmp(h, "data", 4) && !w->data) {
            w->data = at, w->len = (int32_t)n;
        } else if (!memcmp(h, "LIST", 4) && n >= 4 && t && rd(ctx, at, h, 4) == 4 && !memcmp(h, "INFO", 4)) {
            uint32_t i = 4;
            for (int k = 0; k < 40 && i + 8 <= n && rd(ctx, at + (int32_t)i, h, 8) == 8; k++) {
                uint32_t len = jb_le(h + 4, 4);
                i += 8;
                if (len > n - i)
                    break;
                int got = rd(ctx, at + (int32_t)i, v, len < sizeof v ? (int)len : (int)sizeof v), end = 0;
                while (end < got && v[end])
                    end++;
                char num[8];
                jb_copy(num, sizeof num, (const char *)v, end < 7 ? end : 7);
                if (!memcmp(h, "INAM", 4))
                    jb_copy(t->title, sizeof t->title, (const char *)v, end);
                else if (!memcmp(h, "IART", 4))
                    jb_copy(t->artist, sizeof t->artist, (const char *)v, end);
                else if (!memcmp(h, "IPRD", 4))
                    jb_copy(t->album, sizeof t->album, (const char *)v, end);
                else if (!memcmp(h, "IGNR", 4))
                    jb_copy(t->genre, sizeof t->genre, (const char *)v, end);
                else if (!memcmp(h, "ITRK", 4))
                    t->track = jb_atoi(num);
                else if (!memcmp(h, "ICRD", 4))
                    num[4] = 0, t->year = jb_atoi(num);
                i += len + (len & 1);
            }
        }
        if (cut)
            break;
        at += (int32_t)n;
        at += (int32_t)(n & 1);
    }
    if (!w->block || !w->data)
        return false;
    w->len -= w->len % w->block;
    return w->len > 0;
}
/* The sound of n samples, left and right; those of a fast file go two to one. */
static int jb_wav_halves(const struct jb_wav *w) { return w->rate > 96000 ? 4 : w->rate > 48000 ? 2 : 1; }
static int jb_wav_sample(const struct jb_wav *w, const uint8_t *b)
{
    b += w->bytes > 2 ? w->bytes - 2 : 0;
    return w->bytes == 1 ? (*b - 128) * 256 : (int16_t)(b[0] | b[1] << 8);
}
static void jb_wav_make(const struct jb_wav *w, const uint8_t *b, int16_t *out, int n)
{
    int h = jb_wav_halves(w);
    for (int i = 0; i < n; i++) {
        int l = 0, r = 0;
        for (int k = 0; k < h; k++, b += w->block)
            l += jb_wav_sample(w, b), r += jb_wav_sample(w, w->chans > 1 ? b + w->bytes : b);
        *out++ = (int16_t)(l / h), *out++ = (int16_t)(r / h);
    }
}

/* A title from a file name: without its extension, '_' as spaces. */
static void jb_title_from_name(const char *name, char *out, int cap)
{
    int n = (int)strlen(name);
    for (int i = n - 1; i > 0; i--)
        if (name[i] == '.') {
            n = i;
            break;
        }
    jb_copy(out, cap, name, n);
    for (char *c = out; *c; c++)
        if (*c == '_')
            *c = ' ';
    jb_trim(out);
}

static bool jb_has_ext(const char *name, const char *ext)
{
    int n = (int)strlen(name), e = (int)strlen(ext);
    if (n <= e || name[n - e - 1] != '.')
        return false;
    for (int i = 0; i < e; i++)
        if (jb_lower(name[n - e + i]) != ext[i])
            return false;
    return true;
}

/* ---- the station directory (JSON) ----
 * An array of objects; the fields read are name, url_resolved (url if
 * that is empty), tags, countrycode, codec and bitrate. A small reader:
 * it skips what it doesn't need and gives up on anything malformed. */

struct jb_station {
    char name[JB_TITLE];
    char url[256];
    char genre[JB_NAME];
    char country[4];
    int bitrate;
    bool mp3;                           /* codec MP3 (or not said) */
    bool https;
};

struct jb_json {
    const char *s, *e;
};

static void jb_json_ws(struct jb_json *j)
{
    while (j->s < j->e && (*j->s == ' ' || *j->s == '\t' || *j->s == '\n' || *j->s == '\r'))
        j->s++;
}

static int jb_hex(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    c |= 32;
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

/* A string (at j->s, the quote): into out as UTF-8. false: malformed. */
static bool jb_json_string(struct jb_json *j, char *out, int cap)
{
    int k = 0;
    if (j->s >= j->e || *j->s != '"')
        return false;
    j->s++;
    while (j->s < j->e) {
        char c = *j->s++;
        if (c == '"') {
            if (out)
                out[k < cap ? k : cap - 1] = 0;
            return true;
        }
        uint32_t cp = (uint8_t)c;
        if (c == '\\') {
            if (j->s >= j->e)
                return false;
            c = *j->s++;
            switch (c) {
            case 'n': cp = '\n'; break;
            case 't': cp = '\t'; break;
            case 'r': cp = '\r'; break;
            case 'b': cp = 8; break;
            case 'f': cp = 12; break;
            case 'u': {
                if (j->e - j->s < 4)
                    return false;
                cp = 0;
                for (int i = 0; i < 4; i++) {
                    int h = jb_hex(j->s[i]);
                    if (h < 0)
                        return false;
                    cp = cp << 4 | (uint32_t)h;
                }
                j->s += 4;
                if (cp >= 0xd800 && cp < 0xdc00 && j->e - j->s >= 6 && j->s[0] == '\\' && j->s[1] == 'u') {
                    uint32_t lo = 0;
                    bool ok = true;
                    for (int i = 0; i < 4; i++) {
                        int h = jb_hex(j->s[2 + i]);
                        ok = ok && h >= 0;
                        lo = lo << 4 | (uint32_t)(h & 15);
                    }
                    if (ok && lo >= 0xdc00 && lo < 0xe000) {
                        cp = 0x10000 + ((cp - 0xd800) << 10) + (lo - 0xdc00);
                        j->s += 6;
                    }
                }
                break;
            }
            default: cp = (uint8_t)c; break;    /* \" \\ \/ */
            }
            if (out)
                k = jb_put_utf8(out, k, cap, cp);
        } else if (out && k + 1 < cap) {
            out[k++] = c;                       /* UTF-8 bytes as they come */
        }
    }
    return false;
}

static bool jb_json_skip(struct jb_json *j, int depth);

static bool jb_json_skip(struct jb_json *j, int depth)
{
    jb_json_ws(j);
    if (j->s >= j->e || depth > 32)
        return false;
    char c = *j->s;
    if (c == '"')
        return jb_json_string(j, NULL, 0);
    if (c == '{' || c == '[') {
        char close = c == '{' ? '}' : ']';
        j->s++;
        jb_json_ws(j);
        if (j->s < j->e && *j->s == close) {
            j->s++;
            return true;
        }
        for (;;) {
            if (c == '{') {
                jb_json_ws(j);
                if (!jb_json_string(j, NULL, 0))
                    return false;
                jb_json_ws(j);
                if (j->s >= j->e || *j->s++ != ':')
                    return false;
            }
            if (!jb_json_skip(j, depth + 1))
                return false;
            jb_json_ws(j);
            if (j->s >= j->e)
                return false;
            char d = *j->s++;
            if (d == close)
                return true;
            if (d != ',')
                return false;
        }
    }
    /* a number, true, false, null */
    const char *st = j->s;
    while (j->s < j->e && *j->s != ',' && *j->s != '}' && *j->s != ']' && *j->s != ' ' && *j->s != '\n' &&
           *j->s != '\r' && *j->s != '\t')
        j->s++;
    return j->s > st;
}

/* Stations from the directory's answer (a JSON array): how many were
 * read, at most max. */
static int jb_parse_stations(const char *json, int len, struct jb_station *out, int max)
{
    struct jb_json j = { json, json + len };
    int n = 0;
    jb_json_ws(&j);
    if (j.s >= j.e || *j.s++ != '[')
        return 0;
    jb_json_ws(&j);
    if (j.s < j.e && *j.s == ']')
        return 0;
    while (n < max) {
        jb_json_ws(&j);
        if (j.s >= j.e || *j.s != '{') {
            if (!jb_json_skip(&j, 1))
                return n;
        } else {
            j.s++;
            struct jb_station st;
            memset(&st, 0, sizeof st);
            st.mp3 = true;
            char url[256] = "", url_res[256] = "", name[256] = "", tags[256] = "", cc[8] = "", codec[16] = "";
            jb_json_ws(&j);
            if (j.s < j.e && *j.s == '}')
                j.s++;
            else
                for (;;) {
                    char key[32];
                    jb_json_ws(&j);
                    if (!jb_json_string(&j, key, sizeof key))
                        return n;
                    jb_json_ws(&j);
                    if (j.s >= j.e || *j.s++ != ':')
                        return n;
                    jb_json_ws(&j);
                    char *dst = NULL;
                    int cap = 0;
                    if (!strcmp(key, "name")) dst = name, cap = sizeof name;
                    else if (!strcmp(key, "url")) dst = url, cap = sizeof url;
                    else if (!strcmp(key, "url_resolved")) dst = url_res, cap = sizeof url_res;
                    else if (!strcmp(key, "tags")) dst = tags, cap = sizeof tags;
                    else if (!strcmp(key, "countrycode")) dst = cc, cap = sizeof cc;
                    else if (!strcmp(key, "codec")) dst = codec, cap = sizeof codec;
                    if (dst && j.s < j.e && *j.s == '"') {
                        if (!jb_json_string(&j, dst, cap))
                            return n;
                    } else if (!strcmp(key, "bitrate") && j.s < j.e && *j.s >= '0' && *j.s <= '9') {
                        while (j.s < j.e && *j.s >= '0' && *j.s <= '9') {
                            if (st.bitrate < 100000)
                                st.bitrate = st.bitrate * 10 + (*j.s - '0');
                            j.s++;
                        }
                    } else if (!jb_json_skip(&j, 2)) {
                        return n;
                    }
                    jb_json_ws(&j);
                    if (j.s >= j.e)
                        return n;
                    char d = *j.s++;
                    if (d == '}')
                        break;
                    if (d != ',')
                        return n;
                }
            utf8_to_macroman(name, st.name, sizeof st.name);
            jb_trim(st.name);
            const char *u = url_res[0] ? url_res : url;
            jb_copy(st.url, sizeof st.url, u, -1);
            jb_trim(st.url);
            /* the first tag, as the genre */
            int t = 0;
            while (tags[t] && tags[t] != ',')
                t++;
            tags[t] = 0;
            utf8_to_macroman(tags, st.genre, sizeof st.genre);
            jb_trim(st.genre);
            if (st.genre[0] >= 'a' && st.genre[0] <= 'z')
                st.genre[0] = (char)(st.genre[0] - 32);
            jb_copy(st.country, sizeof st.country, cc, -1);
            if (codec[0]) {
                char c[16];
                int i = 0;
                for (; codec[i] && i < 15; i++)
                    c[i] = (char)jb_lower(codec[i]);
                c[i] = 0;
                st.mp3 = !strcmp(c, "mp3");
            }
            st.https = (jb_lower(st.url[0]) == 'h' && jb_lower(st.url[4]) == 's');
            if (st.name[0] && st.url[0])
                out[n++] = st;
        }
        jb_json_ws(&j);
        if (j.s >= j.e)
            return n;
        char d = *j.s++;
        if (d == ']' || d != ',')
            return n;
    }
    return n;
}

/* ---- playlists that point at streams ---- */

/* The first http:// URL in a .pls ("File1=...") or .m3u (a line that
 * isn't a #comment) file's text. false: none. */
static bool jb_playlist_url(const char *text, int n, char *out, int cap)
{
    const char *p = text, *e = text + n;
    while (p < e) {
        const char *l = p;
        while (p < e && *p != '\n' && *p != '\r')
            p++;
        const char *le = p;
        while (p < e && (*p == '\n' || *p == '\r'))
            p++;
        while (l < le && (*l == ' ' || *l == '\t'))
            l++;
        if (l < le && *l == '#')
            continue;
        if (le - l > 4 && jb_lower(l[0]) == 'f' && jb_lower(l[1]) == 'i' && jb_lower(l[2]) == 'l' && jb_lower(l[3]) == 'e') {
            const char *q = l;
            while (q < le && *q != '=')
                q++;
            if (q < le)
                l = q + 1;
        }
        while (le > l && (le[-1] == ' ' || le[-1] == '\t'))
            le--;
        if (le - l > 7 && jb_lower(l[0]) == 'h' && jb_lower(l[1]) == 't' && jb_lower(l[2]) == 't' && jb_lower(l[3]) == 'p') {
            jb_copy(out, cap, l, (int)(le - l));
            return true;
        }
    }
    return false;
}

/* ---- ICY ---- */

/* A header's value from a response head (name without the colon, case
 * ignored): true if it is there. */
static bool jb_header(const char *head, int n, const char *name, char *out, int cap)
{
    int nl = (int)strlen(name);
    const char *p = head, *e = head + n;
    while (p < e) {
        const char *l = p;
        while (p < e && *p != '\n')
            p++;
        const char *le = p;
        if (p < e)
            p++;
        if (le > l && le[-1] == '\r')
            le--;
        if (le - l > nl && l[nl] == ':') {
            int i = 0;
            while (i < nl && jb_lower(l[i]) == jb_lower(name[i]))
                i++;
            if (i == nl) {
                const char *v = l + nl + 1;
                while (v < le && (*v == ' ' || *v == '\t'))
                    v++;
                jb_copy(out, cap, v, (int)(le - v));
                return true;
            }
        }
    }
    return false;
}

/* The title in an ICY metadata block ("StreamTitle='Artist - Song';"),
 * in Mac Roman (servers send UTF-8 or Latin-1: invalid UTF-8 is taken
 * as Latin-1). false: none. */
static bool jb_icy_title(const char *meta, int n, char *out, int cap)
{
    static const char key[] = "StreamTitle='";
    int kl = (int)sizeof key - 1;
    for (int i = 0; i + kl <= n; i++) {
        if (memcmp(meta + i, key, (size_t)kl))
            continue;
        int s = i + kl, e = s;
        while (e < n && meta[e] && !(meta[e] == '\'' && (e + 1 >= n || meta[e + 1] == ';' || !meta[e + 1])))
            e++;
        char raw[256];
        jb_copy(raw, sizeof raw, meta + s, e - s);
        /* valid UTF-8? */
        bool utf8 = true;
        for (int k = 0; raw[k] && utf8; k++) {
            uint8_t c = (uint8_t)raw[k];
            int more = c < 0x80 ? 0 : (c & 0xe0) == 0xc0 ? 1 : (c & 0xf0) == 0xe0 ? 2 : (c & 0xf8) == 0xf0 ? 3 : -1;
            if (more < 0)
                utf8 = false;
            for (int m = 1; m <= more && utf8; m++)
                if (((uint8_t)raw[k + m] & 0xc0) != 0x80)
                    utf8 = false;
            if (utf8)
                k += more;
        }
        if (utf8)
            utf8_to_macroman(raw, out, cap);
        else
            jb_id3_text(0, (const uint8_t *)raw, (int)strlen(raw), out, cap);
        jb_trim(out);
        return true;
    }
    return false;
}

/* The ICY de-interleaver: sound bytes and metadata blocks are mixed in
 * the stream; feed it what arrives and it hands back the sound bytes
 * (in place, at the front of buf) and keeps the latest title. */
struct jb_icy {
    int metaint;                        /* 0: no metadata in the stream */
    int left;                           /* sound bytes before the next block */
    int meta_len, meta_got;             /* in a block: its length, bytes read */
    char meta[4096 + 1];
    char title[128];
    bool new_title;
};

static void jb_icy_start(struct jb_icy *c, int metaint)
{
    memset(c, 0, sizeof *c);
    c->metaint = metaint > 0 && metaint < 1 << 20 ? metaint : 0;
    c->left = c->metaint;
    c->meta_len = -1;
}

static int jb_icy_feed(struct jb_icy *c, uint8_t *buf, int n)
{
    if (!c->metaint)
        return n;
    int o = 0, i = 0;
    while (i < n) {
        if (c->left > 0) {
            int k = n - i < c->left ? n - i : c->left;
            memmove(buf + o, buf + i, (size_t)k);
            o += k, i += k, c->left -= k;
        } else if (c->meta_len < 0) {
            c->meta_len = buf[i++] * 16;
            c->meta_got = 0;
            if (!c->meta_len) {
                c->meta_len = -1;
                c->left = c->metaint;
            }
        } else {
            int k = n - i < c->meta_len - c->meta_got ? n - i : c->meta_len - c->meta_got;
            memcpy(c->meta + c->meta_got, buf + i, (size_t)k);
            c->meta_got += k, i += k;
            if (c->meta_got == c->meta_len) {
                char t[128];
                if (jb_icy_title(c->meta, c->meta_len, t, sizeof t) && strcmp(t, c->title)) {
                    jb_copy(c->title, sizeof c->title, t, -1);
                    c->new_title = true;
                }
                c->meta_len = -1;
                c->left = c->metaint;
            }
        }
    }
    return o;
}

/* ---- times ---- */

static void jb_format_time(uint32_t ms, char *out, int cap)
{
    uint32_t s = ms / 1000;
    if (s >= 3600)
        ksnprintf(out, (size_t)cap, "%u:%02u:%02u", s / 3600, s / 60 % 60, s % 60);
    else
        ksnprintf(out, (size_t)cap, "%u:%02u", s / 60, s % 60);
}
