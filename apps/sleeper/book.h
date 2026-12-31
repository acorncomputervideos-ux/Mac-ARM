#include "apps/common/owner.gen.h"
#pragma once
/* Death Takes the Sleeper: the title, and the names at the end. */
static const char *const title_words[3] = { "A New Case", "Go On", "Open a Case" };
static int title_at(int x, int y) { return y >= 160 && y < 186 && x >= 12 && x < 312 && (x - 12) % 100 < 96 ? (x - 12) / 100 : -1; }
static void draw_title(void)
{
    picture(n_pics - 1);
    for (int k = 0; k < 4; k++) {           /* smoke from the chimney, over the hills and away */
        int a = (P.t / 2 + k * 32) & 127;
        glow(286 - a * 3 / 4, 96 - a / 3 + sn(a + k * 40) / 60, 5 + a / 9, 120, 124, 150, 50 - a * 50 / 128);
    }
    for (int i = 0; i < 90; i++) {          /* snow: far, nearer, and near */
        int z = i % 3, v = 2 + z, x = (i * 7919 + P.t * v * 2 / 3) % (SW + 20), y = (i * 104729 % 997 + P.t * v / 2) % RH;
        x += sn(P.t * 2 + i * 23) / 50;
        dot(x - 10, y, z == 2 ? 0xffffff : z ? 0xb8c4e4 : 0x7884b0);
        if (z == 2)
            dot(x - 9, y, 0xd0d8f0);
    }
    bar_(RH);
    for (int j = 0; j < OWNER_H; j++)
        for (int i = 0; i < OWNER_W; i++)
            if (owner_at(i, j))
                dot(SW - OWNER_W - 2 + i, RH - 14 + j, 0x100c18), dot(SW - OWNER_W - 3 + i, RH - 15 + j, 0xe8dcc0);
    int over = title_at(P.mx, P.my);
    for (int i = 0; i < 3; i++) {
        bool off = i == 1 && !P.can_resume;
        raised(12 + i * 100, 160, 96, 26, off ? 0x2c2430 : over == i ? 0x7c5038 : 0x4c3444, false);
        text(12 + i * 100 + 48 - text_w(title_words[i], 20) / 2, 167, title_words[i], 20, off ? 0x6c6068 : over == i ? 0xfff0c0 : 0xe0c890, 1);
    }
}
static const char *const credit_lines[] = {
    "DEATH TAKES THE SLEEPER", "", "The second case of Mr. Tessel,", "a mystery for Ninefold", "", "", "with", "Anatole Tessel", "Miss Winifred Bell", "", "Miss Elspeth Rannoch, author", "Lady Kilbrannan, publisher", "Major Tulloch, whose ice was perfect",
    "Mr. Tibbs, who heard the mouse", "Dr. Sinclair, who counted the blood", "Duncan McPhee, and his flat-topped threes", "Guard Tosh: forty years, one accident", "Monsieur Pocock, of Bermondsey", "Rab Gillespie, now quite full", "Angus Orr, who had visitors",
    "Wee Tam, knight to bishop five", "P.C. Mackay, and the goose", "Mrs. Lawes, who is still there", "Edwin, first over the door", "", "and Miss Augusta Thorne,", "who did not look it up", "", "", "*1", "*2", "*3", "", "", "No haggis was harmed.", "It got away.", "", "",
    "Auld Lang Syne is everybody's.", "All the rest is original.", "", "", "THE END" };
