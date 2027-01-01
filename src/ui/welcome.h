#pragma once
#include "gfx/gfx.h"
/*
 * The welcome and the login screen (1.9; docs/WELCOME.md): the first start
 * has an opening with music, asks for a name, a picture, a password if one
 * is wanted, a look and the Wi-Fi, and then Edwin shows the desktop. Each
 * start after that begins with the login screen. Original words, music and
 * drawing. The password keeps people out of the desktop; what is on the
 * card is not scrambled, and another computer can read it.
 */
struct welcome_spot { rect_t at; const char *say; };
struct welcome_desk {
    void (*apply)(void);                        /* draw the desktop again, as it is now set up */
    int (*spots)(struct welcome_spot *s, int cap);      /* what Edwin shows */
};
/* Keeps the start-up screen, to go on from: before the desktop is drawn, with gfx_hold on. */
void welcome_before(void);
bool welcome_due(void);                         /* nobody has been welcomed yet */
void welcome_run(const struct welcome_desk *d);
void welcome_tour(const struct welcome_desk *d);        /* Edwin's round only */
void welcome_account(void);                     /* name, picture and password, later */

enum login_said { LOGIN_IN, LOGIN_RESTART, LOGIN_SHUTDOWN };
bool login_wanted(bool woken);                  /* at the start, or when the screen saver ends */
/* locked: programs are open behind it, so it can't restart. */
enum login_said login_run(bool locked);

const char *user_name(void);                    /* "" if nobody said */
bool user_has_password(void);
