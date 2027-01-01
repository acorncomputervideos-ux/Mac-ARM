#pragma once
/*
 * Ninefold Navigator - the portable core (original code): URLs, HTTP responses
 * and an HTML reader that lays a page out into runs of text, ready to
 * draw. It has no Toolbox calls, so the host test (tests/host/
 * test_browser.c) compiles it as it is; the application (browser.c)
 * includes core.c.
 *
 * Written from the specifications: RFC 3986 (URLs, resolving relative
 * references), RFC 9112 (HTTP/1.1 messages, chunked coding), and the
 * HTML Living Standard (tags, character references). It is not a port
 * of another browser.
 *
 * The includer provides the types (stdint, bool, size_t) and memcpy,
 * memmove, memset, memcmp and strlen.
 */

/* ---- URLs ---- */
#ifndef BW_URL_MAX                      /* (the BBC's podcasts end at addresses of 2,300) */
#define BW_URL_MAX 4096
#endif

struct bw_url {
    char scheme[12];          /* lower case: http, https, file, about */
    char host[128];           /* lower case */
    int port;                 /* 0: the scheme's default */
    char path[BW_URL_MAX];    /* with the query, without the fragment; "/" at least */
    char frag[96];            /* without '#' */
};

/* Parse an absolute URL, or what someone typed in the address bar:
 * "example.com/x" means http://example.com/x. false: not a URL. */
bool bw_url_parse(const char *s, struct bw_url *u);
/* The URL as text (the default port left out), with its fragment if any. */
void bw_url_format(const struct bw_url *u, char *out, int cap);
/* Resolve `ref` (from a link or a form) against the absolute URL `base`
 * (RFC 3986 section 5.2, with dot segments removed). */
void bw_url_resolve(const char *base, const char *ref, char *out, int cap);
/* Append s to out (at most cap with the NUL) with characters a URL query
 * may not carry percent-encoded and spaces as '+' (forms). */
void bw_url_encode(char *out, int cap, const char *s);

/* ---- HTTP ---- */
struct bw_http {
    int status;               /* 200, 301, ... */
    char location[BW_URL_MAX];
    bool too_far;             /* there is one, but it is longer than that: half an address is none */
    char ctype[64];           /* lower case, without parameters: "text/html" */
    char charset[24];         /* lower case, or "" */
    char filename[64];        /* what Content-Disposition calls it, or "" */
    bool attachment;          /* the server says: save it, don't show it */
    bool chunked;
    long length;              /* Content-Length, -1: not given */
};

/* The head of a response in buf[0..n): the length of the head (the body
 * starts there), 0 if it is not all there yet, -1 if it is not HTTP. */
int bw_http_head(const char *buf, size_t n, struct bw_http *h);
/* Undo chunked transfer coding in place: the body's new length. */
size_t bw_http_dechunk(char *body, size_t n);
/* The same as it arrives, a piece at a time: zero the state first. The
 * piece shrinks in place to what belongs to the body; done: the last
 * chunk has come (or what came makes no sense). */
struct bw_chunks { uint32_t left; uint8_t state; bool any, done; };
size_t bw_chunk_feed(struct bw_chunks *c, char *d, size_t n);

/* ---- Pages ---- */
enum bw_charset { BW_UTF8, BW_LATIN1, BW_MACROMAN };

/* Text styles: family, size and face packed in a byte. */
enum { BW_SANS = 0, BW_SERIF = 1, BW_MONO = 2, BW_HEAD = 3 };
enum { BW_BOLD = 1, BW_ITALIC = 2, BW_ULINE = 4 };
#define BW_STYLE(fam, size_ix, face) ((uint8_t)((fam) << 6 | (face) << 3 | (size_ix)))
#define BW_FAMILY(s) ((s) >> 6)
#define BW_FACE(s) (((s) >> 3) & 7)
#define BW_SIZE_IX(s) ((s) & 7)
extern const uint8_t bw_sizes[8];       /* points: 9, 10, 12, 14, 18, 24, 30, 36 */

enum bw_kind { BW_TEXT, BW_RULE, BW_BULLET, BW_FIELD, BW_BUTTON, BW_CHECK,
               BW_MENU,                 /* a <select>: a pop-up menu */
               BW_IMAGE,                /* a picture's place */
               BW_FILL,                 /* a background (rgb), behind what follows it */
               BW_FRAME };              /* a table cell's edge */
enum bw_colour { BW_BLACK, BW_LINK, BW_GREY, BW_RED };

struct bw_run {
    int32_t x, y;             /* text: the baseline's left end; boxes: top left */
    int32_t w;
    int32_t h;                /* boxes: their height; text: ascent + descent */
    uint32_t rgb;             /* 0xRRGGBB */
    uint8_t kind, style, colour;
    uint8_t join;             /* text: enum bw_join, how it follows the run before */
    int16_t link;             /* -1: none */
    int16_t input;            /* a form field's index, -1: none */
    int16_t image;            /* BW_IMAGE, and the picture of a BW_FILL: its index, -1: none */
    int16_t box;              /* how its box is drawn: in boxes, -1: plainly */
    uint8_t layer;            /* drawn after those with a lower one (1: as most are) */
    uint32_t text;            /* in pool */
    uint32_t at;              /* where in the HTML what it is from stands: its text, or its tag */
    uint16_t len;
};

enum bw_join { BW_APART, BW_WRAPPED, BW_CUT, BW_CELL };  /* a new line or place; the line was full; a word was cut; the next cell of a table */

#define BW_VALUE_MAX 4000
struct bw_input {
    int16_t form;             /* -1: not in a form */
    uint8_t type;             /* enum bw_input_type */
    bool checked;
    bool area;                /* a <textarea>: lines, with \n between them */
    int16_t noptions, chosen; /* BW_IN_SELECT */
    uint32_t options;         /* in pool: each one's words, NUL, its value, NUL; a field's: what it says while empty */
    uint32_t at;              /* its tag in the HTML */
    char name[48];
    char value[BW_VALUE_MAX];
};
enum bw_input_type { BW_IN_TEXT, BW_IN_PASSWORD, BW_IN_HIDDEN, BW_IN_SUBMIT, BW_IN_CHECK, BW_IN_RADIO, BW_IN_SELECT };

struct bw_image {
    uint32_t src, alt;        /* in pool; alt in Mac Roman */
    int32_t w, h;             /* the place it was given; 0: none yet, its words stand there */
};

/* What a style sheet says of how a box is drawn. */
#define BW_STOPS 6
struct bw_box {
    uint32_t edge, shade;     /* the colours of its edge and its shadow */
    uint32_t back;            /* and, of a field or button, of what is in it */
    uint8_t solid;            /* of 255: how much of the run's own colour there is (BW_FILL); how solid a picture is */
    uint8_t shade_solid, thick;
    uint8_t blur;
    int16_t sx, sy, spread;   /* the shadow's place and how much larger it is */
    int16_t round[4];         /* corners: top left, top right, bottom right, bottom left */
    uint8_t fit;              /* BW_FIT_: how its picture fills it */
    uint8_t repeat;           /* 1: across, 2: down */
    bool over;                /* the gradient is in front of the picture */
    bool px_pct, py_pct, w_pct, h_pct;
    int16_t px, py;           /* where the picture is: pixels, or hundredths of the room left over */
    int16_t pw, ph;           /* BW_FIT_SIZE: pixels or per cent, 0: as the other one has it */
    uint8_t nstops, radial;
    int16_t angle;            /* degrees, 0: upwards */
    struct { uint32_t rgb; uint8_t solid, at; } stop[BW_STOPS];         /* at: per cent */
};
enum { BW_FIT_FILL, BW_FIT_INSIDE, BW_FIT_COVER, BW_FIT_OWN, BW_FIT_SIZE };

struct bw_form {
    uint32_t action;          /* in pool, "" for the page itself */
    bool post;
};

struct bw_anchor {
    uint32_t name;            /* in pool */
    int32_t y;
};

#define BW_MAX_LINKS 4000
#define BW_MAX_INPUTS 200
#define BW_MAX_FORMS 32
#define BW_MAX_ANCHORS 512
#define BW_MAX_IMAGES 300
#define BW_MAX_SHEETS 24
#define BW_MAX_BOXES 2000
#define BW_MAX_CELLS 6000     /* in tables being laid out at one time */
#define BW_MAX_COLS 40
#define BW_MAX_NEST 14        /* tables, columns and floats in one another */

struct bw_doc {
    /* given by the caller */
    char *pool;               /* the page's text and strings */
    uint32_t pool_cap;
    struct bw_run *runs;
    int runs_cap;
    int (*measure)(void *ctx, uint8_t style, const char *s, int n);
    void (*metrics)(void *ctx, uint8_t style, int *ascent, int *descent);
    void *ctx;
    /* A picture's own size once it is known (else false: the page keeps
     * its place by its width and height, or shows its words). May be NULL. */
    bool (*picture)(void *ctx, const char *src, int *w, int *h);

    /* A style sheet's text once it is here (else false: it is listed in
     * sheets, and the page laid out again when it has come). May be NULL. */
    bool (*sheet)(void *ctx, const char *href, const char **css, size_t *n);
    bool no_sheets;           /* leave the page's style sheets out */
    /* Has the page a link goes to been read? May be NULL. */
    bool (*visited)(void *ctx, const char *href);
    int tall;                 /* the window's height, 0: not known */
    /* Pictures in the page itself may be listed: an <svg> or a "data:" one
     * as "\1kind,hash,from,to,colour,fill" (kind s or d; in the HTML). */
    bool inside;
    int zoom;                 /* text larger or smaller by so many sizes */

    /* the result */
    uint32_t sheets[BW_MAX_SHEETS];       /* each <link rel=stylesheet>'s href, in pool */
    int nsheets;
    uint32_t pool_n;
    int nruns;
    uint32_t links[BW_MAX_LINKS];         /* each link's href, in pool */
    int nlinks;
    struct bw_input inputs[BW_MAX_INPUTS];
    int ninputs;
    struct bw_form forms[BW_MAX_FORMS];
    int nforms;
    struct bw_anchor anchors[BW_MAX_ANCHORS];
    int nanchors;
    struct bw_image images[BW_MAX_IMAGES];
    int nimages;
    struct bw_box boxes[BW_MAX_BOXES];
    int nboxes;
    uint8_t layers;           /* those there are, a bit for each */
    uint32_t bg;              /* the page's colour, 0xRRGGBB */
    char title[128];          /* Mac Roman */
    char base[BW_URL_MAX];    /* <base href>, or "" */
    char next[BW_URL_MAX];    /* where <meta http-equiv=refresh> sends the reader, or "" */
    int next_wait;            /* after so many seconds */
    int32_t width, height;    /* what the page takes */
    bool truncated;           /* too big: the rest was left out */
};

/* Lay the page out `width` pixels wide. html: the document's bytes;
 * plain: text/plain (shown as it is, in the fixed-width font). */
/* Where <body> is left out of a page that has one all the same, for its
 * sheets to find; n: nowhere. */
size_t bw_body_gap(const char *h, size_t n);
void bw_layout(struct bw_doc *d, const char *html, size_t n, enum bw_charset cs, bool plain, int width);
/* What a <meta charset> or the bytes themselves say, when the response
 * didn't (http_charset may be "" or NULL). */
enum bw_charset bw_guess_charset(const char *html, size_t n, const char *http_charset);
/* The run at x, y (page coordinates) or -1. */
int bw_hit(const struct bw_doc *d, int32_t x, int32_t y);
/* The place in the page's text nearest to x, y: a run and an offset in
 * it. false: there is no text. */
struct bw_place { int run, off; };
bool bw_place_at(const struct bw_doc *d, int32_t x, int32_t y, struct bw_place *p);
/* The page's text from a to b in Mac Roman, lines ended by CR; its length
 * (cut to cap - 1). */
int bw_copy_text(const struct bw_doc *d, struct bw_place a, struct bw_place b, char *out, int cap);
/* The next place `what` stands at or after `from`, capitals or not, across
 * line ends and changes of style. */
bool bw_find(const struct bw_doc *d, const char *what, struct bw_place from, struct bw_place *start, struct bw_place *end);
/* A colour as HTML and style sheets write it: "#fc0", "navy", "rgb(1,2,3)". */
bool bw_colour(const char *s, uint32_t *rgb);
/* The y of an anchor (a fragment), or -1. */
int32_t bw_anchor_y(const struct bw_doc *d, const char *name);
/* One Unicode character as Mac Roman ('?' if it has none). */
uint8_t bw_mac_roman(uint32_t cp);
