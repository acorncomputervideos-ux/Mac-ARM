/* The switcher's keys: see tabkeys.h. Original code. */
#include "toolbox/tabkeys.h"
#include "events.h"

enum { K_Q = 0x14, K_RETURN = 0x28, K_ESC = 0x29, K_TAB = 0x2b, K_RIGHT = 0x4f, K_LEFT = 0x50, K_DOWN = 0x51, K_UP = 0x52 };
static uint32_t held_by;                /* MOD_CMD or MOD_OPTION; 0: nobody is choosing */
static bool fresh;
static struct tab_news news;
static uint32_t ours[8];                /* keys whose going down we kept, a bit each: so is their coming up */

static void over(enum tab_act act)
{
    held_by = 0;
    news.act = act;
    fresh = true;
}

bool tab_key(uint8_t usage, uint32_t mods, bool down)
{
    uint32_t *o = &ours[usage >> 5], bit = 1u << (usage & 31);
    if (!down) {
        bool was = *o & bit;
        *o &= ~bit;
        tab_mods(mods);
        return was;
    }
    if (!held_by) {
        if (usage != K_TAB || (mods & MOD_CTRL) || !(mods & (MOD_CMD | MOD_OPTION)) || news.act)
            return false;
        held_by = mods & MOD_CMD ? MOD_CMD : MOD_OPTION;
    }
    *o |= bit;
    fresh = true;
    switch (usage) {
    case K_TAB:    news.steps += mods & MOD_SHIFT ? -1 : 1; break;
    case K_RIGHT: case K_DOWN: news.steps++; break;
    case K_LEFT:  case K_UP:   news.steps--; break;
    case K_Q:      news.quit = true; break;
    case K_RETURN: over(TAB_GO); break;
    case K_ESC:    over(TAB_CANCEL); break;
    }
    return true;
}

void tab_mods(uint32_t mods)
{
    if (held_by && !(mods & held_by))
        over(TAB_GO);
}

bool tab_held(void) { return held_by != 0; }
bool tab_fresh(void) { return fresh; }

struct tab_news tab_take(void)
{
    struct tab_news n = news;
    news = (struct tab_news){ 0, false, TAB_NONE };
    fresh = false;
    return n;
}

void tab_forget(void)
{
    held_by = 0;
    tab_take();
}
