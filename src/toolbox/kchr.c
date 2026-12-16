/*
 * Keyboard layouts - original implementation (see kchr.h).
 *
 * A 'KCHR' maps a key and the modifier keys held to a character: a
 * modifier map picks one of its 128-byte tables, the table gives the
 * character for the virtual key code. A 0 there may be a dead key: the
 * next key completes it (^ then e: ê); one that does not complete it
 * types the accent and then itself.
 */
#include "toolbox/kchr.h"
#include "toolbox/resource.h"
#include "toolbox/memory.h"
#include "heap.h"
#include "kprintf.h"
#include "settings.h"

#define KCHR_TYPE FOUR_CC('K', 'C', 'H', 'R')

static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }

/* The dead-key record for (table, key): its offset, or 0. With idx >= 0,
 * the record at that index instead. */
static uint32_t dead_rec(const uint8_t *k, uint32_t len, uint32_t at, int table, int vk, int idx)
{
    if (at + 2 > len)
        return 0;
    int n = get16(k + at);
    at += 2;
    for (int i = 0; i < n; i++) {
        if (at + 4 > len)
            return 0;
        int pairs = get16(k + at + 2);
        if (idx >= 0 ? i == idx : (k[at] == table && k[at + 1] == vk))
            return at;
        at += 4 + 2 * (uint32_t)pairs + 2;
    }
    return 0;
}

static int dead_index(const uint8_t *k, uint32_t len, uint32_t at, int table, int vk)
{
    uint32_t r = dead_rec(k, len, at, table, vk, -1);
    if (!r)
        return -1;
    for (int i = 0;; i++)
        if (dead_rec(k, len, at, 0, 0, i) == r)
            return i;
}

uint32_t kchr_translate(const uint8_t *k, uint32_t len, uint16_t keycode, uint32_t *state)
{
    if (!k || len < 260)
        return 0;
    int mods = keycode >> 8, vk = keycode & 0x7f;
    bool up = keycode & 0x80;
    int ntab = get16(k + 258), table = k[2 + mods];
    uint32_t dead_at = 260 + (uint32_t)ntab * 128;
    if (table >= ntab || dead_at > len)
        return 0;
    uint8_t ch = k[260 + (uint32_t)table * 128 + (uint32_t)vk];
    if (up)
        return ch;
    if (state && *state) {
        /* the key after a dead key: a completion, or the accent then the key */
        uint32_t r = dead_rec(k, len, dead_at, 0, 0, (int)*state - 1);
        *state = 0;
        if (r) {
            int pairs = get16(k + r + 2);
            if (r + 4 + 2 * (uint32_t)pairs + 2 > len)
                return ch;
            uint8_t accent = k[r + 4 + 2 * pairs + 1];
            if (ch)
                for (int i = 0; i < pairs; i++)
                    if (k[r + 4 + 2 * i] == ch)
                        return k[r + 5 + 2 * i];
            if (!ch) {                          /* another dead key: the first accent, and wait */
                int d = dead_index(k, len, dead_at, table, vk);
                if (d >= 0)
                    *state = (uint32_t)d + 1;
                return accent;
            }
            return (uint32_t)accent << 16 | ch;
        }
        return ch;
    }
    if (!ch && state) {
        int d = dead_index(k, len, dead_at, table, vk);
        if (d >= 0)
            *state = (uint32_t)d + 1;
    }
    return ch;
}

/* ---- the layout in use ---- */
static uint8_t *cur;
static uint32_t cur_len;
static int16_t cur_id = -1;
static char cur_name[32];
static uint32_t dead_state;

static void pname(const uint8_t *p, char *out, int cap)
{
    int n = p[0] < cap - 1 ? p[0] : cap - 1;
    for (int i = 0; i < n; i++)
        out[i] = (char)p[1 + i];
    out[n] = 0;
}

bool kbd_set_layout(int16_t id)
{
    Handle h = GetResource(KCHR_TYPE, id);
    if (!h)
        return false;
    uint32_t n = (uint32_t)GetHandleSize(h);
    uint8_t *copy = kmalloc(n);
    if (!copy)
        return false;
    memcpy(copy, HandleBytes(h), n);
    uint8_t name[256];
    int16_t rid;
    ResType t;
    GetResInfo(h, &rid, &t, name);
    kfree(cur);
    cur = copy;
    cur_len = n;
    cur_id = id;
    pname(name, cur_name, sizeof cur_name);
    dead_state = 0;
    return true;
}

int16_t kbd_layout(void) { return cur_id; }
const char *kbd_layout_name(void) { return cur_id >= 0 ? cur_name : "U.S."; }

int kbd_layouts(char names[][32], int16_t *ids, int max)
{
    int n = CountResources(KCHR_TYPE), k = 0;
    for (int i = 1; i <= n && k < max; i++) {
        Handle h = GetIndResource(KCHR_TYPE, (int16_t)i);
        if (!h)
            continue;
        uint8_t name[256];
        ResType t;
        GetResInfo(h, &ids[k], &t, name);
        pname(name, names[k], 32);
        k++;
    }
    return k;
}

static bool set_by_name(const char *want)
{
    char names[24][32];
    int16_t ids[24];
    int n = kbd_layouts(names, ids, 24);
    for (int i = 0; i < n; i++)
        if (!strcmp(names[i], want))
            return kbd_set_layout(ids[i]);
    return false;
}

void kbd_load_setting(void)
{
    const char *want = settings_get("keyboard.layout", "U.S.");
    if (!set_by_name(want) && !kbd_set_layout(0))
        kprintf("keyboard: no layouts\n");
    else
        kprintf("keyboard: layout %s\n", kbd_layout_name());
}

bool kbd_choose(const char *name)
{
    if (!set_by_name(name))
        return false;
    settings_set("keyboard.layout", name);
    return true;
}

/* What a key gives with these modifiers in the current layout, leaving
 * the typing's dead-key state alone (Key Caps): the character, or 0;
 * a dead key gives its own character with 0x10000 added. */
uint32_t kbd_key_cap(uint8_t vk, uint16_t modifiers)
{
    if (!cur)
        return 0;
    uint32_t state = 0;
    uint32_t r = kchr_translate(cur, cur_len, (uint16_t)((modifiers & 0xff00) | (vk & 0x7f)), &state);
    if (!r && state) {                  /* a dead key: what it gives followed by a space */
        r = kchr_translate(cur, cur_len, 0x31, &state);
        return (r & 0xff) | 0x10000;
    }
    return r & 0xff;
}

uint32_t kbd_translate(uint8_t vk, uint16_t modifiers, bool up, uint8_t fallback)
{
    if (!cur)
        return fallback;
    uint32_t r = kchr_translate(cur, cur_len, (uint16_t)((modifiers & 0xff00) | (up ? 0x80 : 0) | (vk & 0x7f)),
                                &dead_state);
    /* nothing in the layout and not a dead key: a function key and the like */
    return r || dead_state ? r : fallback;
}
