/* Host test for src/toolbox/tabkeys.c: the keys of the switcher. */
#include <stdio.h>
#include <stdlib.h>
#include "events.h"
#include "toolbox/tabkeys.h"
#define CHECK(c) do { if (!(c)) { printf("tabkeys: line %d: %s\n", __LINE__, #c); exit(1); } } while (0)
enum { TAB = 0x2b, A = 0x04, Q = 0x14, ESC = 0x29, LEFT = 0x50, RIGHT = 0x4f };

static struct tab_news take(void) { struct tab_news n = tab_take(); return n; }
int main(void)
{
    /* nobody's business: Tab alone, letters, Ctrl-Alt-Tab */
    CHECK(!tab_key(TAB, 0, true) && !tab_key(TAB, 0, false) && !tab_key(A, MOD_CMD, true) && !tab_key(A, MOD_CMD, false));
    CHECK(!tab_key(TAB, MOD_CTRL | MOD_OPTION, true) && !tab_fresh() && !tab_held());
    /* a quick tap: all over before anyone looks */
    CHECK(tab_key(TAB, MOD_CMD, true) && tab_key(TAB, MOD_CMD, false));
    tab_mods(0);
    CHECK(tab_fresh() && !tab_held());
    struct tab_news n = take();
    CHECK(n.steps == 1 && n.act == TAB_GO && !n.quit && !tab_fresh());
    /* held, back and forth, other keys kept from the program, Shift let go in between */
    CHECK(tab_key(TAB, MOD_OPTION, true));
    CHECK(tab_held() && take().steps == 1 && tab_held());
    CHECK(tab_key(TAB, MOD_OPTION, true) && tab_key(TAB, MOD_OPTION | MOD_SHIFT, true) && tab_key(TAB, MOD_OPTION | MOD_SHIFT, true));
    tab_mods(MOD_OPTION);
    n = take();
    CHECK(n.steps == -1 && n.act == TAB_NONE);
    CHECK(tab_key(RIGHT, MOD_OPTION, true) && tab_key(RIGHT, MOD_OPTION, true) && tab_key(LEFT, MOD_OPTION, true) && tab_key(A, MOD_OPTION, true));
    CHECK(take().steps == 1);
    CHECK(tab_key(Q, MOD_OPTION, true) && take().quit && !take().quit);
    /* let go while a key is down: its coming up is still ours, once */
    tab_mods(0);
    CHECK(take().act == TAB_GO && take().act == TAB_NONE);
    CHECK(tab_key(A, 0, false) && !tab_key(A, 0, false) && !tab_key(A, 0, true));
    /* letting go is seen from a key too */
    CHECK(tab_key(TAB, MOD_CMD, true));
    CHECK(tab_key(TAB, 0, false) && take().act == TAB_GO && !tab_held());
    /* Escape */
    CHECK(tab_key(TAB, MOD_CMD, true) && tab_key(ESC, MOD_CMD, true) && !tab_held());
    n = take();
    CHECK(n.act == TAB_CANCEL && tab_key(ESC, MOD_CMD, false));
    tab_mods(0);
    CHECK(!tab_fresh());
    tab_key(TAB, MOD_CMD, true);
    tab_forget();
    CHECK(!tab_held() && !tab_fresh());
    puts("tabkeys: Command-Tab goes where it should");
    return 0;
}
