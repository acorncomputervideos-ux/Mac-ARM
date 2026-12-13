#pragma once
/*
 * Web Browser - the portable core (original code): URLs, HTTP responses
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
#define BW_URL_MAX 1024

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
    char ctype[64];           /* lower case, without parameters: "text/html" */
    char charset[24];         /* lower case, or "" */
    bool chunked;
    long length;              /* Content-Length, -1: not given */
};

/* The head of a response in buf[0..n): the length of the head (the body
 * starts there), 0 if it is not all there yet, -1 if it is not HTTP. */
int bw_http_head(const char *buf, size_t n, struct bw_http *h);
/* Undo chunked transfer coding in place: the body's new length. */
size_t bw_http_dechunk(char *body, size_t n);

/* ---- Pages ---- */
enum bw_charset { BW_UTF8, BW_LATIN1, BW_MACROMAN };

/* Text styles: family, size and face packed in a byte. */
enum { BW_SANS = 0, BW_SERIF = 1, BW_MONO = 2, BW_HEAD = 3 };
enum { BW_BOLD = 1, BW_ITALIC = 2, BW_ULINE = 4 };
#define BW_STYLE(fam, size_ix, face) ((uint8_t)((fam) << 6 | (face) << 3 | (size_ix)))
#define BW_FAMILY(s) ((s) >> 6)
#define BW_FACE(s) (((s) >> 3) & 7)
#define BW_SIZE_IX(s) ((s) & 7)
extern const uint8_t bw_sizes[6];       /* points: 9, 10, 12, 14, 18, 24 */

enum bw_kind { BW_TEXT, BW_RULE, BW_BULLET, BW_FIELD, BW_BUTTON, BW_CHECK };
enum bw_colour { BW_BLACK, BW_LINK, BW_GREY, BW_RED };

struct bw_run {
    int32_t x, y;             /* text: the baseline's left end; boxes: top left */
    int32_t w;
    int16_t h;                /* boxes: their height; text: ascent + descent */
    uint8_t kind, style, colour;
    int16_t link;             /* -1: none */
    int16_t input;            /* a form field's index, -1: none */
    uint32_t text;            /* in pool */
    uint16_t len;
};

struct bw_input {
    int16_t form;             /* -1: not in a form */
    uint8_t type;             /* enum bw_input_type */
    bool checked;
    char name[48];
    char value[160];
};
enum bw_input_type { BW_IN_TEXT, BW_IN_PASSWORD, BW_IN_HIDDEN, BW_IN_SUBMIT, BW_IN_CHECK, BW_IN_RADIO };

struct bw_form {
    uint32_t action;          /* in pool, "" for the page itself */
    bool post;
};

struct bw_anchor {
    uint32_t name;            /* in pool */
    int32_t y;
};

#define BW_MAX_LINKS 4000
#define BW_MAX_INPUTS 64
#define BW_MAX_FORMS 16
#define BW_MAX_ANCHORS 512

struct bw_doc {
    /* given by the caller */
    char *pool;               /* the page's text and strings */
    uint32_t pool_cap;
    struct bw_run *runs;
    int runs_cap;
    int (*measure)(void *ctx, uint8_t style, const char *s, int n);
    void (*metrics)(void *ctx, uint8_t style, int *ascent, int *descent);
    void *ctx;

    /* the result */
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
    char title[128];          /* Mac Roman */
    char base[BW_URL_MAX];    /* <base href>, or "" */
    int32_t width, height;    /* what the page takes */
    bool truncated;           /* too big: the rest was left out */
};

/* Lay the page out `width` pixels wide. Embedded <style> rules and
 * inline style attributes support simple element, class and ID selectors;
 * font family/size/weight/style, text color, underline, text alignment
 * and display:none. External stylesheets and box layout are not handled.
 * `plain`: text/plain (shown as it is, in the fixed-width font). */
void bw_layout(struct bw_doc *d, const char *html, size_t n, enum bw_charset cs, bool plain, int width);
/* What a <meta charset> or the bytes themselves say, when the response
 * didn't (http_charset may be "" or NULL). */
enum bw_charset bw_guess_charset(const char *html, size_t n, const char *http_charset);
/* The run at x, y (page coordinates) or -1. */
int bw_hit(const struct bw_doc *d, int32_t x, int32_t y);
/* The y of an anchor (a fragment), or -1. */
int32_t bw_anchor_y(const struct bw_doc *d, const char *name);
/* One Unicode character as Mac Roman ('?' if it has none). */
uint8_t bw_mac_roman(uint32_t cp);
