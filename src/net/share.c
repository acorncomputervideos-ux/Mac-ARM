/*
 * File sharing: see share.h. Original code.
 *
 * One thread polls a handful of connections; each is a small state
 * machine (read the request, then send a page, send a file or take one),
 * so an idle browser connection holds nobody up. One request a
 * connection. What it will and won't do:
 *  - only computers on the same local network get an answer (the peer's
 *    address must be in this computer's subnet);
 *  - everything needs the password, which gives a random key kept in a
 *    cookie (HttpOnly, SameSite=Strict: other sites can't use it);
 *    wrong passwords are slowed down;
 *  - paths are walked name by name in the listings, exactly as listed,
 *    so "..", short names and other spellings of a name get nowhere;
 *  - names that start with a dot, hidden items, and the "ninefold" folder
 *    (settings, passwords, keys) are not shared, except its log.txt;
 *  - a file sent here never replaces one: it gets another name. Nothing
 *    can be deleted from afar.
 */
#include "share.h"
#include "errors.h"
#include "fat.h"
#include "heap.h"
#include "kprintf.h"
#include "mutex.h"
#include "net.h"
#include "rng.h"
#include "sched.h"
#include "timer.h"
#include "vfs.h"

#define NCONN 8
#define REQ_MAX 4096
#define CHUNK 16384
#define KEY_LEN 32
#define IDLE_US 20000000ull
#define PATH_CAP 700

uint16_t share_port = 80;

static mutex_t lk = MUTEX_INIT("share");
static struct share_status st;
static char password[SHARE_PASSWORD_MAX + 1], key[KEY_LEN + 1];

enum { FREE, READING, SENDING, TAKING, ENDING };
static struct conn {
    int state, h;
    uint64_t since;                     /* the last sign of life */
    char *req;
    int rn, body;                       /* bytes read; where the body starts */
    char *out;                          /* what is to be sent */
    int on, oc, op;
    bool nomem, head;
    struct vfs_file *f;                 /* then this file */
    uint64_t left;
    struct fat_file *up;                /* or a file coming in */
    struct fat_vol *vol;
    char *part, *final;                 /* its paths on the volume while it comes and after */
    char name[VFS_MAX_NAME];
} conns[NCONN];
static uint8_t chunk[CHUNK];
static int listener = -1;
static uint64_t locked_until;
static int wrong;

/* ---- strings ---- */
static size_t len(const char *s) { return strlen(s); }
static char low(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static bool starts(const char *s, const char *with)
{
    while (*with)
        if (*s++ != *with++)
            return false;
    return true;
}
static bool starts_nocase(const char *s, const char *with)
{
    while (*with)
        if (low(*s++) != *with++)
            return false;
    return true;
}
static bool same_nocase(const char *a, const char *b)
{
    for (; *a && low(*a) == low(*b); a++, b++) { }
    return low(*a) == low(*b);
}
/* Takes as long whatever is wrong with it. */
static bool secret_eq(const char *a, const char *b)
{
    size_t n = len(b);
    unsigned d = (unsigned)(len(a) ^ n);
    for (size_t i = 0; i < n; i++)
        d |= (unsigned)(i < len(a) ? a[i] : 0) ^ (unsigned)b[i];
    return n && !d;
}

static void put_n(struct conn *c, const char *s, int n)
{
    if (c->on + n > c->oc && !c->nomem) {
        int cap = MAX(c->oc * 2, c->on + n + 4096);
        char *t = kmalloc((size_t)cap);
        if (!t) {
            c->nomem = true;
            return;
        }
        memcpy(t, c->out ? c->out : "", (size_t)c->on);
        kfree(c->out);
        c->out = t;
        c->oc = cap;
    }
    if (c->nomem)
        return;
    memcpy(c->out + c->on, s, (size_t)n);
    c->on += n;
}
static void put(struct conn *c, const char *s) { put_n(c, s, (int)len(s)); }

static void put_html(struct conn *c, const char *s)
{
    for (; *s; s++)
        if (*s == '<') put(c, "&lt;");
        else if (*s == '>') put(c, "&gt;");
        else if (*s == '&') put(c, "&amp;");
        else if (*s == '"') put(c, "&quot;");
        else if (*s == '\'') put(c, "&#39;");
        else put_n(c, s, 1);
}

static bool plain(char ch)
{
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' ||
           ch == '.';
}
static void put_url(struct conn *c, const char *s)
{
    for (; *s; s++) {
        char t[4];
        if (plain(*s) || *s == '/') {
            put_n(c, s, 1);
        } else {
            ksnprintf(t, sizeof t, "%%%02x", (unsigned)(uint8_t)*s);
            put_n(c, t, 3);
        }
    }
}
static int hexval(char ch)
{
    ch = low(ch);
    return ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : -1;
}
/* %xx (and, in a form, + for a space), up to a character in `stop`. */
static bool unescape(const char *s, const char *stop, bool form, char *out, size_t cap)
{
    size_t n = 0;
    for (; *s; s++) {
        for (const char *t = stop; *t; t++)
            if (*s == *t)
                goto end;
        char ch = *s;
        if (ch == '%') {
            int a = hexval(s[1]), b = a < 0 ? -1 : hexval(s[2]);
            if (b < 0)
                return false;
            ch = (char)(a * 16 + b);
            s += 2;
            if (!ch)
                return false;
        } else if (ch == '+' && form) {
            ch = ' ';
        }
        if (n + 1 >= cap)
            return false;
        out[n++] = ch;
    }
end:
    out[n] = 0;
    return true;
}

/* A header's value (the name in lower case with its colon), or "". */
static void header(const struct conn *c, const char *name, char *out, size_t cap)
{
    size_t n = 0;
    for (const char *p = c->req; *p; p++) {
        if (*p != '\n' || !starts_nocase(p + 1, name))
            continue;
        p += 1 + len(name);
        while (*p == ' ' || *p == '\t')
            p++;
        while (*p && *p != '\r' && *p != '\n' && n + 1 < cap)
            out[n++] = *p++;
        break;
    }
    out[n] = 0;
}

static bool number(const char *s, uint64_t *out)
{
    uint64_t v = 0;
    if (*s < '0' || *s > '9')
        return false;
    for (; *s >= '0' && *s <= '9'; s++) {
        if (v > 1ull << 50)
            return false;
        v = v * 10 + (uint64_t)(*s - '0');
    }
    *out = v;
    return true;
}

/* ---- replies ---- */
static void head_begin(struct conn *c, const char *status, const char *type)
{
    char b[400];
    c->on = c->op = 0;
    ksnprintf(b, sizeof b,
              "HTTP/1.1 %s\r\nServer: Ninefold\r\nConnection: close\r\nContent-Type: %s\r\n"
              "X-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\nX-Frame-Options: DENY\r\n"
              "Content-Security-Policy: default-src 'none'; img-src 'self'; style-src 'self'; script-src 'self'; "
              "connect-src 'self'; form-action 'self'\r\n", status, type);
    put(c, b);
}

/* A whole reply: the page's text goes after its length is known. */
static void reply(struct conn *c, const char *status, const char *type, const char *more, const char *body, int n)
{
    char b[64];
    head_begin(c, status, type);
    put(c, more);
    ksnprintf(b, sizeof b, "Content-Length: %d\r\n\r\n", n);
    put(c, b);
    if (!c->head)
        put_n(c, body, n);
    c->state = SENDING;
}
static void say(struct conn *c, const char *status, const char *text)
{
    reply(c, status, "text/plain; charset=utf-8", "Cache-Control: no-store\r\n", text, (int)len(text));
}
static void go_to(struct conn *c, const char *where, const char *cookie)
{
    char b[300];
    ksnprintf(b, sizeof b, "Location: %s\r\nCache-Control: no-store\r\n%s", where, cookie);
    reply(c, "303 See Other", "text/plain", b, "", 0);
}

static const char css[] =
    "body{margin:0;background:#8f86c8;color:#000;font:15px Charcoal,'Lucida Grande',system-ui,sans-serif}"
    "main{max-width:720px;margin:24px auto;background:#ddd;border:1px solid #000;box-shadow:2px 2px 0 #0006}"
    "h1{font-size:15px;margin:0;padding:6px 10px;text-align:center;border-bottom:1px solid #000;"
    "background:repeating-linear-gradient(#eee 0 1px,#bbb 1px 3px)}h1 span{background:#ddd;padding:0 10px}"
    ".in{padding:14px}ul{list-style:none;margin:0;padding:0;background:#fff;border:1px solid #888}"
    "li{border-top:1px solid #ddd}li:first-child{border:0}li a{display:flex;gap:10px;padding:10px 12px;color:#000;"
    "text-decoration:none}li a:hover{background:#d8d8f8}li b{font-weight:400;flex:1;overflow-wrap:anywhere}"
    "li i{font-style:normal;color:#666;white-space:nowrap}.d b{font-weight:700}"
    ".d b:before{content:'';display:inline-block;width:16px;height:11px;margin-right:8px;background:#a8a8f0;"
    "border:1px solid #404080;border-radius:2px;vertical-align:-1px}"
    "button,input[type=password]{font:inherit;padding:6px 14px;border:1px solid #000;border-radius:4px;background:#eee}"
    "input[type=password]{background:#fff;width:14em;max-width:100%;box-sizing:border-box}"
    ".bar{display:flex;gap:8px;flex-wrap:wrap;margin:0 0 12px}.bar p{margin:6px 0;flex:1 1 100%}"
    "#drop{border:2px dashed #888;background:#eee;padding:14px;text-align:center;margin:12px 0 0}"
    "#drop.on{border-color:#404080;background:#d8d8f8}progress{width:100%}p{margin:10px 0}.err{color:#a00}"
    "@media(max-width:720px){main{margin:0;border-width:0 0 1px}}";

static const char js[] =
    "'use strict';(()=>{const $=i=>document.getElementById(i),d=$('drop');if(!d)return;"
    "const pick=$('pick'),bar=$('bar'),msg=$('msg'),here=location.pathname.replace(/\\/?$/,'/');let busy=false;"
    "const one=(f,i,n)=>new Promise((ok,no)=>{const x=new XMLHttpRequest();"
    "x.open('PUT',here+encodeURIComponent(f.name));"
    "x.upload.onprogress=e=>{bar.hidden=false;bar.max=e.total||1;bar.value=e.loaded;"
    "msg.textContent='Sending '+f.name+(n>1?' ('+(i+1)+' of '+n+')':'')+'\\u2026'};"
    "x.onload=()=>x.status<300?ok(x.responseText):no(x.responseText||'It did not work.');"
    "x.onerror=()=>no('The connection was lost.');x.send(f)});"
    "const send=async fs=>{if(busy||!fs.length)return;busy=true;try{let i=0;for(const f of fs)await one(f,i++,fs.length);"
    "location.reload()}catch(e){msg.textContent=e;msg.className='err';bar.hidden=true}busy=false};"
    "$('choose').onclick=()=>pick.click();pick.onchange=()=>send([...pick.files]);"
    "addEventListener('dragover',e=>{e.preventDefault();d.className='on'});"
    "addEventListener('dragleave',()=>d.className='');"
    "addEventListener('drop',e=>{e.preventDefault();d.className='';send([...e.dataTransfer.files])});"
    "$('new').onclick=async()=>{const n=prompt('Name of the new folder:','New Folder');if(!n)return;"
    "const r=await fetch(here+encodeURIComponent(n)+'?folder',{method:'PUT'});"
    "if(r.ok)location.reload();else{msg.textContent=await r.text();msg.className='err'}}})();";

/* A page is built in `out`, then sent with its length: this moves it. */
static void page_begin(struct conn *c, const char *title)
{
    c->on = 0;
    put(c, "<!DOCTYPE html><html lang=\"en\"><meta charset=\"utf-8\"><meta name=\"viewport\" "
           "content=\"width=device-width,initial-scale=1\"><title>");
    put_html(c, title);
    put(c, "</title><link rel=\"stylesheet\" href=\"/share.css\"><main><h1><span>");
    put_html(c, title);
    put(c, "</span></h1><div class=\"in\">");
}
static void page_end(struct conn *c, const char *status)
{
    put(c, "</div></main><script src=\"/share.js\"></script></html>\n");
    char *page = c->out;
    int n = c->on;
    bool lost = c->nomem;
    c->out = NULL;
    c->on = c->oc = 0;
    c->nomem = false;
    if (lost)
        say(c, "503 Service Unavailable", "This computer is short of memory.");
    else
        reply(c, status, "text/html; charset=utf-8", "Cache-Control: no-store\r\n", page, n);
    kfree(page);
}

static void login_page(struct conn *c, const char *why)
{
    page_begin(c, "Ninefold file sharing");
    put(c, "<p>Type the password shown in Sharing, in the menu at the left of the menu bar on the Ninefold computer.</p>");
    if (why) {
        put(c, "<p class=\"err\">");
        put_html(c, why);
        put(c, "</p>");
    }
    put(c, "<form method=\"post\" action=\"/sign-in\" class=\"bar\"><input type=\"password\" name=\"p\" "
           "aria-label=\"Password\" autocomplete=\"current-password\" autofocus required> "
           "<button>Sign In</button></form>");
    page_end(c, why ? "403 Forbidden" : "200 OK");
}

/* ---- what is shared ---- */
static bool may_see(const char *dir, const struct vfs_dirent *d)
{
    if (d->name[0] == '.' || d->hidden || d->finder_flags & 0x4000)
        return false;
    int slashes = 0;
    for (const char *p = dir; *p; p++)
        slashes += *p == '/';
    return !(slashes == 1 && same_nocase(d->name, "ninefold"));       /* at the top of a disk */
}

struct find {
    const char *dir, *want;
    struct vfs_dirent *d;
    bool found;
};
static int find_cb(void *ctx, const struct vfs_dirent *d)
{
    struct find *f = ctx;
    if (strcmp(d->name, f->want) || !may_see(f->dir, d))
        return 0;
    *f->d = *d;
    f->found = true;
    return 1;
}

/* The path in the address ("/files/NINEBOOT/Music/A%20song.mp3"), to a
 * path of ours, checking each name against the listing. With `last`, the
 * last name need not exist and goes there. */
static int find_path(const char *url, char *path, struct vfs_dirent *d, char *last)
{
    static char full[PATH_CAP];
    if (!unescape(url, "? ", false, full, sizeof full))
        return E_INVAL;
    memset(d, 0, sizeof *d);
    d->dir = true;
    path[0] = 0;
    const char *p = full;
    for (int depth = 0;; depth++) {
        while (*p == '/')
            p++;
        if (!*p)
            return last ? E_INVAL : 0;
        char name[VFS_MAX_NAME];
        size_t n = 0;
        while (*p && *p != '/') {
            if (n + 1 >= sizeof name)
                return E_NOENT;
            name[n++] = *p++;
        }
        name[n] = 0;
        const char *q = p;
        while (*q == '/')
            q++;
        if (last && !*q) {
            if (!depth || !d->dir)
                return E_INVAL;
            ksnprintf(last, VFS_MAX_NAME, "%s", name);
            return 0;
        }
        if (!d->dir)
            return E_NOENT;
        if (!depth) {
            bool ok = false;
            for (int i = 0; i < vfs_volume_count(); i++)
                ok |= !strcmp(vfs_volume(i)->name, name);
            if (!ok)
                return E_NOENT;
        } else {
            struct find f = { path, name, d, false };
            int r = vfs_list(path, find_cb, &f);
            if (r)
                return r;
            if (!f.found)
                return E_NOENT;
        }
        size_t at = len(path);
        if (at + n + 2 > PATH_CAP)
            return E_INVAL;
        ksnprintf(path + at, PATH_CAP - at, "/%s", name);
    }
}

static const char *type_of(const char *name)
{
    static const char *const t[][2] = {
        { ".jpg", "image/jpeg" }, { ".jpeg", "image/jpeg" }, { ".png", "image/png" }, { ".gif", "image/gif" }, { ".webp", "image/webp" }, { ".svg", "image/svg+xml" },
        { ".bmp", "image/bmp" }, { ".txt", "text/plain; charset=utf-8" }, { ".pdf", "application/pdf" },
        { ".mp3", "audio/mpeg" }, { ".wav", "audio/wav" }, { ".mp4", "video/mp4" }, { ".mov", "video/quicktime" },
    };
    size_t n = len(name);
    for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) {
        size_t k = len(t[i][0]);
        if (n > k && same_nocase(name + n - k, t[i][0]))
            return t[i][1];
    }
    return NULL;                        /* saved, never shown: web pages too */
}

struct item { char name[VFS_MAX_NAME]; uint64_t size; bool dir; };
struct gather { struct item *v; int n, cap; const char *dir; bool more; };
static int gather_cb(void *ctx, const struct vfs_dirent *d)
{
    struct gather *g = ctx;
    if (!may_see(g->dir, d))
        return 0;
    if (g->n == g->cap) {
        g->more = true;
        return 1;
    }
    struct item *it = &g->v[g->n++];
    ksnprintf(it->name, sizeof it->name, "%s", d->name);
    it->size = d->size;
    it->dir = d->dir;
    return 0;
}
static bool after(const struct item *a, const struct item *b)
{
    if (a->dir != b->dir)
        return b->dir;
    const char *x = a->name, *y = b->name;
    while (*x && low(*x) == low(*y))
        x++, y++;
    return (uint8_t)low(*x) > (uint8_t)low(*y);
}

static void size_text(uint64_t n, char *b, size_t cap)
{
    if (n < 1024)
        ksnprintf(b, cap, "%u bytes", (unsigned)n);
    else if (n < 1048576)
        ksnprintf(b, cap, "%u KB", (unsigned)((n + 512) / 1024));
    else
        ksnprintf(b, cap, "%u.%u MB", (unsigned)(n / 1048576), (unsigned)(n % 1048576 * 10 / 1048576));
}

static void link_to(struct conn *c, const char *path, const char *name, bool dir, const char *note)
{
    put(c, dir ? "<li class=\"d\"><a href=\"/files" : "<li><a href=\"/files");
    put_url(c, path);
    if (name[0]) {
        put(c, "/");
        put_url(c, name);
    }
    put(c, "\"><b>");
    put_html(c, name[0] ? name : path + 1);
    put(c, "</b><i>");
    put(c, note);
    put(c, "</i></a></li>");
}

static void folder_page(struct conn *c, const char *path)
{
    if (!path[0]) {                     /* the disks */
        page_begin(c, "Ninefold");
        put(c, "<ul>");
        for (int i = 0; i < vfs_volume_count(); i++) {
            char p[40];
            ksnprintf(p, sizeof p, "/%s", vfs_volume(i)->name);
            link_to(c, p, "", true, vfs_volume(i)->writable ? "" : "read only");
        }
        put(c, "<li><a href=\"/log.txt\"><b>Start-up log</b><i>log.txt</i></a></li></ul>"
               "<form method=\"post\" action=\"/sign-out\" class=\"bar\"><p></p><button>Sign Out</button></form>");
        page_end(c, "200 OK");
        return;
    }
    struct gather g = { NULL, 0, 2000, path, false };
    g.v = kmalloc(sizeof *g.v * (size_t)g.cap);
    int *at = kmalloc(sizeof *at * (size_t)g.cap);
    int r = g.v && at ? vfs_list(path, gather_cb, &g) : E_NOMEM;
    if (r) {
        kfree(g.v);
        kfree(at);
        say(c, "500 Internal Server Error", vfs_strerror(r));
        return;
    }
    for (int i = 0; i < g.n; i++) {
        int j = i;
        for (; j > 0 && after(&g.v[at[j - 1]], &g.v[i]); j--)
            at[j] = at[j - 1];
        at[j] = i;
    }
    const char *leaf = path;
    for (const char *p = path; *p; p++)
        if (*p == '/')
            leaf = p + 1;
    struct vfs_volume *v;
    const char *rel;
    bool can = !vfs_resolve(path, &v, &rel) && v->writable && v->kind == VFS_FAT;
    page_begin(c, leaf);
    char up[PATH_CAP];
    ksnprintf(up, sizeof up, "%s", path);
    up[MAX(0, leaf - path - 1)] = 0;
    put(c, "<div class=\"bar\"><a href=\"/files");
    put_url(c, up);
    put(c, "\"><button type=\"button\" tabindex=\"-1\">&larr; Back</button></a>");
    if (can)
        put(c, "<button id=\"choose\" type=\"button\">Send Files Here&hellip;</button>"
               "<button id=\"new\" type=\"button\">New Folder&hellip;</button><input id=\"pick\" type=\"file\" multiple hidden>");
    put(c, "</div><ul>");
    if (!g.n)
        put(c, "<li><a><b>This folder is empty.</b></a></li>");
    for (int i = 0; i < g.n; i++) {
        const struct item *it = &g.v[at[i]];
        char b[32] = "";
        if (!it->dir)
            size_text(it->size, b, sizeof b);
        link_to(c, path, it->name, it->dir, b);
    }
    put(c, "</ul>");
    if (g.more)
        put(c, "<p>There is more here than fits on this page.</p>");
    if (can)
        put(c, "<div id=\"drop\"><span id=\"msg\">Or drop files anywhere on this page.</span>"
               "<progress id=\"bar\" hidden></progress></div>");
    kfree(g.v);
    kfree(at);
    page_end(c, "200 OK");
}

static void note_last(const char *what, const char *name)
{
    mutex_lock(&lk);
    ksnprintf(st.last, sizeof st.last, "%s \"%s\".", what, name);
    mutex_unlock(&lk);
    kprintf("share: %s \"%s\"\n", what, name);
}

static void send_file(struct conn *c, const char *path, const char *name)
{
    int err;
    struct vfs_file *f = vfs_open(path, VFS_DATA, &err);
    if (!f) {
        say(c, err == E_NOENT ? "404 Not Found" : "500 Internal Server Error", vfs_strerror(err));
        return;
    }
    uint64_t size = vfs_size(f), from = 0, to = size ? size - 1 : 0;
    char range[80], b[160];
    bool part = false;
    header(c, "range:", range, sizeof range);
    if (starts_nocase(range, "bytes=") && size) {
        const char *p = range + 6;
        uint64_t a = 0, z = 0;
        bool ha = number(p, &a);
        while (*p >= '0' && *p <= '9')
            p++;
        bool ok = *p == '-', hz = ok && number(p + 1, &z);
        for (p++; ok && *p >= '0' && *p <= '9'; p++) { }
        ok = ok && !*p && (ha || hz);           /* one range only; others get it all */
        if (ok && !ha) {                        /* the last z bytes */
            a = z < size ? size - z : 0;
            z = size - 1;
        } else if (ok && !hz) {
            z = size - 1;
        }
        if (ok && (a >= size || z < a)) {
            vfs_close(f);
            ksnprintf(b, sizeof b, "Content-Range: bytes */%llu\r\n", (unsigned long long)size);
            reply(c, "416 Range Not Satisfiable", "text/plain", b, "", 0);
            return;
        }
        if (ok) {
            part = true;
            from = a;
            to = MIN(z, size - 1);
        }
    }
    if (from && vfs_seek(f, from)) {
        vfs_close(f);
        say(c, "500 Internal Server Error", "That file can't be read.");
        return;
    }
    const char *type = type_of(name);
    head_begin(c, part ? "206 Partial Content" : "200 OK", type ? type : "application/octet-stream");
    put(c, "Cache-Control: private, no-cache\r\nAccept-Ranges: bytes\r\nContent-Disposition: ");
    put(c, type ? "inline" : "attachment");
    put(c, "; filename*=UTF-8''");
    put_url(c, name);
    if (part) {
        ksnprintf(b, sizeof b, "\r\nContent-Range: bytes %llu-%llu/%llu", (unsigned long long)from, (unsigned long long)to,
                  (unsigned long long)size);
        put(c, b);
    }
    c->left = size ? to - from + 1 : 0;
    ksnprintf(b, sizeof b, "\r\nContent-Length: %llu\r\n\r\n", (unsigned long long)c->left);
    put(c, b);
    c->state = SENDING;
    if (c->head) {
        vfs_close(f);
        return;
    }
    c->f = f;
    if (!from) {
        note_last("Sent", name);
        mutex_lock(&lk);
        st.sent++;
        mutex_unlock(&lk);
    }
}

/* A name from another computer that FAT can hold and that can't pretend
 * to be anything else. */
static bool good_name(char *s)
{
    size_t n = len(s);
    for (size_t i = 0; i < n; i++) {
        uint8_t ch = (uint8_t)s[i];
        if (ch < 32 || ch == 127 || ch == '/' || ch == '\\' || ch == ':' || ch == '*' || ch == '?' || ch == '"' ||
            ch == '<' || ch == '>' || ch == '|')
            s[i] = '_';
    }
    while (n && (s[n - 1] == '.' || s[n - 1] == ' '))
        s[--n] = 0;
    return n && n < 200 && s[0] != '.' && s[0] != ' ';
}

/* "Photo.jpg", or "Photo 2.jpg" if there is one. */
static bool free_name(const char *dir, const char *name, char *out, size_t cap)
{
    struct vfs_dirent d;
    size_t dot = len(name);
    for (size_t i = 1; name[i]; i++)
        if (name[i] == '.')
            dot = i;
    char stem[VFS_MAX_NAME];
    memcpy(stem, name, dot);
    stem[dot] = 0;
    for (int i = 1; i < 1000; i++) {
        int n = i == 1 ? ksnprintf(out, cap, "%s/%s", dir, name) : ksnprintf(out, cap, "%s/%s %d%s", dir, stem, i, name + dot);
        if (n >= (int)cap)
            return false;
        if (vfs_stat(out, &d) == E_NOENT)
            return true;
    }
    return false;
}

static char *kdup(const char *s)
{
    char *t = kmalloc(len(s) + 1);
    if (t)
        memcpy(t, s, len(s) + 1);
    return t;
}

static void drop_upload(struct conn *c)
{
    if (c->up) {
        fat_close(c->up);
        fat_unlink(c->vol, c->part);
        kprintf("share: a file stopped coming; what there was is gone\n");
    }
    c->up = NULL;
    kfree(c->part);
    kfree(c->final);
    c->part = c->final = NULL;
}

static void finish_upload(struct conn *c)
{
    fat_close(c->up);
    c->up = NULL;
    int r = fat_rename(c->vol, c->part, c->final);
    if (r) {
        fat_unlink(c->vol, c->part);
        say(c, "500 Internal Server Error", vfs_strerror(r));
    } else {
        note_last("Got", c->name);
        mutex_lock(&lk);
        st.received++;
        st.changes++;
        mutex_unlock(&lk);
        say(c, "201 Created", "Thank you.");
    }
    drop_upload(c);
}

/* Bytes of the body, as they come. false: the reply is on its way. */
static bool take(struct conn *c, const uint8_t *p, uint32_t n)
{
    n = (uint32_t)MIN((uint64_t)n, c->left);
    if (n) {
        int r = fat_write(c->up, p, n);
        if (r != (int)n) {
            drop_upload(c);
            say(c, "507 Insufficient Storage", r == E_NOSPC || r >= 0 ? "The disk is full." : vfs_strerror(r));
            return false;
        }
        c->left -= n;
    }
    if (c->left)
        return true;
    finish_upload(c);
    return false;
}

static void take_file(struct conn *c, const char *url)
{
    char dir[PATH_CAP], at[PATH_CAP + 40], tmp[PATH_CAP + 40], name[VFS_MAX_NAME], b[40];
    static struct vfs_dirent d;
    int r = find_path(url, dir, &d, name);
    struct vfs_volume *v;
    const char *rel;
    if (!r)
        r = vfs_resolve(dir, &v, &rel);
    if (r || !good_name(name)) {
        say(c, "400 Bad Request", "That name or folder won't do.");
        return;
    }
    if (!v->writable || v->kind != VFS_FAT) {
        say(c, "403 Forbidden", "That disk can't be written to.");
        return;
    }
    if (len(dir) == len(v->name) + 1 && same_nocase(name, "ninefold")) {
        say(c, "403 Forbidden", "Not there.");
        return;
    }
    bool folder = false;
    for (const char *p = url; *p && *p != ' '; p++)
        folder |= starts(p, "?folder ");
    if (folder) {
        ksnprintf(at, sizeof at, "%s/%s", dir, name);
        if ((r = vfs_mkdir(at))) {
            say(c, r == E_EXIST ? "409 Conflict" : "500 Internal Server Error",
                r == E_EXIST ? "There is something with that name already." : vfs_strerror(r));
            return;
        }
        mutex_lock(&lk);
        st.changes++;
        mutex_unlock(&lk);
        note_last("Made the folder", name);
        say(c, "201 Created", "Made.");
        return;
    }
    header(c, "content-length:", b, sizeof b);
    uint64_t size;
    if (!number(b, &size)) {
        say(c, "411 Length Required", "How long is it?");
        return;
    }
    int64_t room = vfs_free_bytes(v);
    if (size >= 0xffffffffull || (room >= 0 && size + 65536 > (uint64_t)room)) {
        say(c, "507 Insufficient Storage", size >= 0xffffffffull ? "That is too big: under 4 GB, please." : "There isn't room for that on the disk.");
        return;
    }
    if (!free_name(dir, name, at, sizeof at)) {
        say(c, "409 Conflict", "There are too many with that name.");
        return;
    }
    ksnprintf(tmp, sizeof tmp, "%s/.arriving-%d", dir, (int)(c - conns));
    const char *rt, *ra;
    vfs_resolve(tmp, &v, &rt);
    vfs_resolve(at, &v, &ra);
    c->vol = v->fat;
    c->part = kdup(rt);
    c->final = kdup(ra);
    ksnprintf(c->name, sizeof c->name, "%s", name);
    int err = E_NOMEM;
    if (c->part && c->final)
        c->up = fat_open(c->vol, c->part, FAT_O_WRITE | FAT_O_CREATE | FAT_O_TRUNC, &err);
    if (!c->up) {
        drop_upload(c);
        say(c, "500 Internal Server Error", vfs_strerror(err));
        return;
    }
    c->left = size;
    c->state = TAKING;
    header(c, "expect:", b, sizeof b);
    if (starts_nocase(b, "100-continue"))
        tcp_send(c->h, "HTTP/1.1 100 Continue\r\n\r\n", 25);
    if (!size || c->rn > c->body)
        take(c, (const uint8_t *)c->req + c->body, (uint32_t)(c->rn - c->body));
}

/* ---- requests ---- */
static bool signed_in(const struct conn *c)
{
    char ck[400];
    header(c, "cookie:", ck, sizeof ck);
    for (const char *p = ck; *p; p++)
        if ((p == ck || p[-1] == ' ' || p[-1] == ';') && starts(p, "ninefold=")) {
            char k[KEY_LEN + 1];
            size_t n = 0;
            for (p += 9; *p && *p != ';' && n < KEY_LEN; p++)
                k[n++] = *p;
            k[n] = 0;
            return secret_eq(k, key);
        }
    return false;
}

static void sign_in(struct conn *c)
{
    char got[SHARE_PASSWORD_MAX + 1] = "", b[160];
    uint64_t now = timer_us();
    if (now < locked_until) {
        login_page(c, "Too many wrong passwords. Wait a minute, then try again.");
        return;
    }
    const char *p = c->req + c->body;
    bool ok = starts(p, "p=") && unescape(p + 2, "&\r\n", true, got, sizeof got) && secret_eq(got, password);
    if (!ok) {
        wrong++;
        locked_until = now + (wrong >= 10 ? 60000000 : 1000000);
        mutex_lock(&lk);
        st.refused++;
        mutex_unlock(&lk);
        login_page(c, "That isn't the password.");
        return;
    }
    wrong = 0;
    ksnprintf(b, sizeof b, "Set-Cookie: ninefold=%s; Path=/; HttpOnly; SameSite=Strict; Max-Age=86400\r\n", key);
    go_to(c, "/", b);
}

static void answer(struct conn *c)
{
    static struct vfs_dirent d;
    char *r = c->req, path[PATH_CAP];
    c->head = starts(r, "HEAD ");
    bool get = c->head || starts(r, "GET "), post = starts(r, "POST ");
    const char *url = r;
    while (*url && *url != ' ')
        url++;
    if (*url)
        url++;
    if (get && starts(url, "/share.css ")) {
        reply(c, "200 OK", "text/css", "Cache-Control: max-age=600\r\n", css, sizeof css - 1);
    } else if (get && starts(url, "/share.js ")) {
        reply(c, "200 OK", "text/javascript", "Cache-Control: max-age=600\r\n", js, sizeof js - 1);
    } else if (post && starts(url, "/sign-in ")) {
        sign_in(c);
    } else if (!signed_in(c)) {
        if (get)
            login_page(c, NULL);
        else
            say(c, "403 Forbidden", "Sign in first.");
    } else if (post && starts(url, "/sign-out ")) {
        go_to(c, "/", "Set-Cookie: ninefold=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0\r\n");
    } else if (get && (starts(url, "/ ") || starts(url, "/files ") || starts(url, "/files/ "))) {
        folder_page(c, "");
    } else if (get && starts(url, "/log.txt ")) {
        send_file(c, "/boot/ninefold/log.txt", "log.txt");
    } else if (get && starts(url, "/files/")) {
        int e = find_path(url + 6, path, &d, NULL);
        if (e)
            say(c, "404 Not Found", "There is nothing with that name here.");
        else if (d.dir)
            folder_page(c, path);
        else
            send_file(c, path, d.name);
    } else if (starts(r, "PUT /files/")) {
        take_file(c, url + 6);
    } else {
        say(c, get ? "404 Not Found" : "405 Method Not Allowed", "There is nothing here.");
    }
}

/* ---- connections ---- */
static void end(struct conn *c, bool abruptly)
{
    if (c->state == FREE)
        return;
    drop_upload(c);
    if (c->f)
        vfs_close(c->f);
    if (c->h >= 0) {
        if (abruptly)
            tcp_abort(c->h);
        else
            tcp_close(c->h);
    }
    kfree(c->req);
    kfree(c->out);
    memset(c, 0, sizeof *c);
    c->h = -1;
}

static void read_request(struct conn *c)
{
    int n = tcp_recv(c->h, c->req + c->rn, (size_t)(REQ_MAX - c->rn));
    if (n == E_AGAIN)
        return;
    if (n <= 0) {
        end(c, n < 0);
        return;
    }
    c->since = timer_us();
    c->rn += n;
    c->req[c->rn] = 0;
    if (!c->body) {
        for (int i = 0; i < c->rn && !c->body; i++) {
            if (!c->req[i]) {           /* no NULs in a request's head */
                end(c, true);
                return;
            }
            if (i + 3 < c->rn && !memcmp(c->req + i, "\r\n\r\n", 4))
                c->body = i + 4;
        }
        if (!c->body) {
            if (c->rn == REQ_MAX)
                say(c, "431 Request Header Fields Too Large", "That is too long.");
            return;
        }
    }
    if (starts(c->req, "POST ")) {      /* a small form: all of it first */
        char b[24];
        uint64_t want;
        header(c, "content-length:", b, sizeof b);
        if (!number(b, &want) || want > (uint64_t)(REQ_MAX - c->body)) {
            say(c, "400 Bad Request", "That is too long.");
            return;
        }
        if ((uint64_t)(c->rn - c->body) < want)
            return;
    }
    answer(c);
}

static void send_more(struct conn *c)
{
    for (int round = 0; round < 16; round++) {
        if (c->op == c->on && c->f && c->left) {
            int n = vfs_read(c->f, chunk, (uint32_t)MIN(c->left, (uint64_t)CHUNK));
            c->on = c->op = 0;
            if (n > 0)
                put_n(c, (const char *)chunk, n);
            if (n <= 0 || c->nomem) {
                end(c, true);           /* too late to say so: the length is wrong */
                return;
            }
            c->left -= (uint64_t)n;
        }
        if (c->op == c->on) {
            tcp_shutdown(c->h);
            c->left = 0;
            c->state = ENDING;
            return;
        }
        int n = tcp_send(c->h, c->out + c->op, (size_t)(c->on - c->op));
        if (n == E_AGAIN || n == 0)
            return;
        if (n < 0) {
            end(c, true);
            return;
        }
        c->op += n;
        c->since = timer_us();
    }
}

static void serve(struct conn *c)
{
    if (timer_us() - c->since > IDLE_US) {
        end(c, true);
        return;
    }
    if (c->state == READING)
        read_request(c);
    for (int round = 0; round < 16 && c->state == TAKING; round++) {
        int n = tcp_recv(c->h, chunk, CHUNK);
        if (n == E_AGAIN)
            break;
        if (n <= 0) {
            end(c, true);
            return;
        }
        c->since = timer_us();
        take(c, chunk, (uint32_t)n);
    }
    if (c->state == SENDING)
        send_more(c);
    for (int round = 0; round < 16 && c->state == ENDING; round++) {
        /* until the other side has it all and closes; what it still sends
         * (a file that was turned down) is read and dropped, or it would
         * see a broken connection and not the answer */
        int n = tcp_recv(c->h, chunk, CHUNK);
        if (n > 0) {
            c->since = timer_us();
            c->left += (uint64_t)n;
            if (c->left < 256u << 20)
                continue;
        }
        if (n != E_AGAIN || (timer_us() - c->since > 3000000 && !tcp_unsent(c->h)))
            end(c, false);
        break;
    }
}

static bool neighbour(int h)
{
    struct net_config cfg;
    uint32_t ip;
    uint16_t port;
    net_get_config(&cfg);
    return tcp_peer(h, &ip, &port) && (ip & cfg.mask) == (cfg.ip & cfg.mask);
}

void share_poll(void)
{
    static bool was;
    static char old[SHARE_PASSWORD_MAX + 1];
    static char want[SHARE_PASSWORD_MAX + 1];
    mutex_lock(&lk);
    bool on = st.on;
    memcpy(want, password, sizeof want);
    mutex_unlock(&lk);
    if (on != was || strcmp(old, want)) {       /* on, off or a new password: start afresh */
        for (int i = 0; i < NCONN; i++)
            end(&conns[i], true);
        was = on;
        memcpy(old, want, sizeof old);
        uint8_t raw[KEY_LEN / 2];
        key[0] = 0;
        if (on && rng_bytes(raw, sizeof raw))
            for (int i = 0; i < KEY_LEN / 2; i++)
                ksnprintf(key + i * 2, 3, "%02x", raw[i]);
        else if (on)
            kprintf("share: no random numbers, so nobody can sign in\n");
        wrong = 0;
        locked_until = 0;
    }
    bool can = on && want[0] && net_ready();
    if (can && listener < 0) {
        listener = tcp_listen(share_port);
        if (listener >= 0)
            kprintf("share: listening on port %d\n", share_port);
    } else if (!can && listener >= 0) {
        tcp_close(listener);
        listener = -1;
        for (int i = 0; i < NCONN; i++)
            end(&conns[i], true);
        kprintf("share: off\n");
    }
    int busy = 0;
    if (listener >= 0) {
        for (int i = 0; i < NCONN; i++) {
            struct conn *c = &conns[i];
            if (c->state == FREE) {
                int h = tcp_accept(listener);
                if (h < 0)
                    continue;
                if (!neighbour(h) || !(c->req = kmalloc(REQ_MAX + 1))) {
                    tcp_abort(h);
                    continue;
                }
                c->h = h;
                c->state = READING;
                c->since = timer_us();
            }
            serve(c);
            busy += c->state != FREE;
        }
    }
    mutex_lock(&lk);
    st.listening = listener >= 0;
    st.in_use = (uint32_t)busy;
    mutex_unlock(&lk);
}

void share_configure(bool on, const char *pw)
{
    mutex_lock(&lk);
    st.on = on;
    ksnprintf(password, sizeof password, "%s", pw);
    mutex_unlock(&lk);
}

void share_get_status(struct share_status *s)
{
    mutex_lock(&lk);
    *s = st;
    mutex_unlock(&lk);
}

bool share_new_password(char *out, size_t cap)
{
    static const char *const word[32] = {
        "fern", "lark", "plum", "kite", "moss", "reed", "wren", "clay", "dune", "frost", "gold", "hazel", "iris", "jade",
        "kelp", "lime", "maple", "north", "olive", "pearl", "quill", "river", "slate", "tulip", "umber", "velvet", "willow",
        "yarn", "zinc", "amber", "birch", "coral",
    };
    uint8_t r[6];
    if (!rng_bytes(r, sizeof r))
        return false;
    unsigned n = (unsigned)(r[2] | r[3] << 8 | (r[4] & 7) << 16) % 10000;
    ksnprintf(out, cap, "%s-%04u-%s", word[r[0] & 31], n, word[r[1] & 31]);
    return true;
}

#ifndef HOST_TEST
static void share_thread(void *arg)
{
    (void)arg;
    for (int i = 0; i < NCONN; i++)
        conns[i].h = -1;
    for (;;) {
        share_poll();
        struct share_status s;
        share_get_status(&s);
        thread_sleep_ms(s.in_use ? 2 : s.listening ? 20 : 250);
    }
}

void share_start(void)
{
    if (!thread_create("share", share_thread, NULL, -1))
        kprintf("share: cannot create thread\n");
}
#endif
