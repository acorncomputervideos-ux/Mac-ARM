#pragma once
/* What there is to hear, and how long each one is in sixtieths of a second. */
/* voice: kick0 chance0 chance1 goal0 goal1 goal2 goal3 goal4 dun0 dun1 again0 own0 own1 save0 save1 save2 post0 post1 wide0 wide1 wide2 foul0 foul1 card0 red0 pen0 off0 off1 corner0 corner1 tackle0 tackle1 cat0 half0 extra0 shoot0 in0 in1 miss0 miss1 chip0 chip1 legs0 full0 cup0 */
/* songs: saints syne ohs claps stripes pies ref */
enum { V_KICK0, V_CHANCE0, V_CHANCE1, V_GOAL0, V_GOAL1, V_GOAL2, V_GOAL3, V_GOAL4, V_DUN0, V_DUN1, V_AGAIN0, V_OWN0, V_OWN1, V_SAVE0, V_SAVE1, V_SAVE2, V_POST0, V_POST1, V_WIDE0, V_WIDE1, V_WIDE2, V_FOUL0, V_FOUL1, V_CARD0, V_RED0, V_PEN0, V_OFF0, V_OFF1, V_CORNER0, V_CORNER1, V_TACKLE0, V_TACKLE1, V_CAT0, V_HALF0, V_EXTRA0, V_SHOOT0, V_IN0, V_IN1, V_MISS0, V_MISS1, V_CHIP0, V_CHIP1, V_LEGS0, V_FULL0, V_CUP0 };
enum { T_SAINTS, T_SYNE, T_OHS, T_CLAPS, T_STRIPES, T_PIES, T_REF };
static const uint16_t v_len[] = { 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150 };
static const uint16_t t_len[] = { 1337, 1177, 1242, 702, 760, 531, 397 };
