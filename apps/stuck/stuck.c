/*
 * Stuck - a program that stops answering when told to, for trying Force
 * Quit (0.994). Original code.
 */
#include "apps/common/app.h"

enum { W = 420, H = 170, OWN = 1, SYS };
static volatile uint32_t turns;

static void draw(void)
{
    cv_rect(0, 0, W, H, 0xdddde2);
    cv_font(kFontSans, 12, 0);
    cv_text(20, 30, "Each button makes this program stop answering for ever.", 0x22222a);
    cv_text(20, 50, "Everything else should go on; Command-Option-Escape", 0x22222a);
    cv_text(20, 68, "opens the Force Quit window, which can end it.", 0x22222a);
    app_draw_buttons();
}

static void button(int id)
{
    for (;;) {
        turns++;
        if (id == SYS)
            TickCount();                /* in and out of the system */
    }
}

static void press(int x, int y, int clicks, int mods) { (void)x, (void)y, (void)clicks, (void)mods; }
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (ch == '1' || ch == '2')
        button(ch - '0');
}
static void command(int menu, int item)
{
    (void)item;
    if (menu == 129)
        app_quit = true;
}
static void start(void)
{
    app_add_button(OWN, B_PUSH, 20, 110, 180, 24, "In its own work");
    app_add_button(SYS, B_PUSH, 220, 110, 180, 24, "Calling the system");
}

int main(void)
{
    static struct app a = { "Stuck", FOUR_CC('N', 'f', 'S', 'k'), W, H, 0, false, start, NULL, draw, press, NULL, NULL,
                            key, NULL, command, NULL, NULL, button, NULL, NULL, { 0, 0, 0, 0 } };
    a.fit = FIT_FIXED;
    return app_run(&a);
}
