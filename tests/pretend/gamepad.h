/* A controller that isn't there, for looking at the panel and the games in
 * an emulator without USB: gamepad.c built with -DGAMEPAD_PRETEND. It plays
 * for four seconds in every eight: the stick goes round, the buttons in turn. */
static const int8_t round_x[8] = { 0, 23, 32, 23, 0, -23, -32, -23 }, round_y[8] = { -32, -23, 0, 23, 32, 23, 0, -23 };
static void pretend(uint64_t now)
{
    static int pad = -1;
    static uint64_t next;
    if (now < next)
        return;
    next = now + 50000;
    if (pad < 0) {
        pad = gamepad_add("Pretend Controller", 0x1234, 0x5678, false, false);
        return;
    }
    uint32_t ms = (uint32_t)(now / 1000), beat = ms / 250 % 32;
    struct pad_raw r = { .axes = 0x27 };        /* X Y Z Rz */
#ifdef PRETEND_RIGHT                            /* for a game: to the right, and A now and then */
    if (map.act[0][PB_LUP] != PA_POINTER) {     /* not in the Finder */
        r.axis[0] = 32767;
        r.buttons = beat % 8 == 0 ? 2 : 0;
    }
#else
    held = true;                                /* only to be looked at: the pointer is the tester's */
    if (beat < 16) {
        r.axis[0] = round_x[beat & 7] * 1000, r.axis[1] = round_y[beat & 7] * 1000;
        r.axis[2] = round_x[(beat + 4) & 7] * 1000, r.axis[5] = round_y[(beat + 4) & 7] * 1000;
        r.buttons = 1u << beat % 13;
        r.hat = (uint8_t)(1 << beat % 4);
    }
#endif
    gamepad_input_raw(pad, &r);
}
