/*
 * The forge, third part (original): the places themselves. x is east, z north,
 * in metres; heights in half metres. Turns: 0 looks north, 64 east.
 */
#define WARM 0xffb060
#define FIRE 0xff7828
#define COLD 0x80a8ff
#define SICK 0xa0ff50
#define WHITE_ 0xe8f0ff
#define RED_ 0xff3020
#define PINK_ 0xff80b0
#define GOLD_ 0xffd860
static void torch(float x, float z, int y) { thing(T_TORCH, x, z, y, 0, 0), lamp(x, z, y + 4.2f, 8, FIRE, 1.5f); }
static void bulb(float x, float z, int y, float r, unsigned c, float k) { thing(T_LAMP, x, z, y, 0, 0), lamp(x, z, y - 1.4f, r, c, k); }  /* y: the roof it hangs from */
static void candles(float x, float z, int y) { thing(T_CANDLES, x, z, y, 0, 0), lamp(x, z, y + 2, 6, WARM, 1.1f); }
static void row_of(int kind, float x, float z, int y, int n, float dx, float dz) { for (int i = 0; i < n; i++) thing(kind, x + i * dx, z + i * dz, y, 0, 0); }

static void redo(int x0, int z0, int x1, int z1, int y0, int y1, int t) { for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) dress(x, y, z, t); }  /* what a room next door has papered over */
static void still(float x0, float z0, float x1, float z1, float y0, float y1, int tex)  /* flat against a wall: a flap, a poster */
{
    mover(MV_STILL, 0, 0, 0, 0, 0, 0, 0, 0, tex, 0);
    struct mover *m = &P.mover[P.nmover - 1];
    m->x0 = (int16_t)(x0 * 256), m->z0 = (int16_t)(z0 * 256), m->x1 = (int16_t)(x1 * 256), m->z1 = (int16_t)(z1 * 256), m->y0 = (int16_t)(y0 * 128), m->y1 = (int16_t)(y1 * 128);
}
/* the way out: a short passage north from the middle of a wall, and a cat flap at the end of it */
static void flap(int x, int z, int y)
{
    room(x - 2, z, x + 2, z + 6, y, y + 6), hole(x - 1, z - 1, x + 1, z, y, y + 4);
    candles(x - 1.5f, z + 5, y), candles(x + 1.5f, z + 5, y);
    still(x - 1, z + 5.85f, x + 1, z + 6, y, y + 4, X_FLAP), lamp(x, z + 4.6f, y + 2.5f, 7, 0x50ff90, 1.8f), finish(x - 1, z + 4, x + 1, z + 6, y, y + 5);
}
static void hidden_room(int x0, int z0, int x1, int z1, int y, int high, int dx0, int dz0, int dx1, int dz1, int outer)       /* the last four: where one gets in */
{
    room(x0, z0, x1, z1, y, y + high);
    hole(dx0, dz0, dx1, dz1, y, y + 4), hidden(dx0, dz0, dx1, dz1, y, y + 4, outer), secret(x0, z0, x1, z1, y, y + high);
    if (dz1 - dz0 == 1) redo(dx0 - 8, dz0, dx1 + 8, dz1, y, y + high, outer); else redo(dx0, dz0 - 8, dx1, dz1 + 8, y, y + high, outer);
}
/* a scratching post, and not a small one: three metres of rope a side, a shelf now and then, and a landing on the top */
static void scratcher(int x, int z, int y, int top)
{
    solid(x - 1, z - 1, x + 4, z + 4, y, y + 1, X_CARPET), solid(x, z, x + 3, z + 3, y + 1, top, X_SISAL);
    static const int8_t way[4][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
    for (int k = 0, h = y + 6; h < top - 3; h += 5, k++) { int dx = way[k % 4][0], dz = way[k % 4][1]; solid(x + dx * 3, z + dz * 3, x + 3 + dx * 3, z + 3 + dz * 3, h, h + 1, X_CARPET), thing(k & 1 ? T_MILK : T_TREAT, x + 1.5f + dx * 3, z + 1.5f + dz * 3, h + 1, 0, 0); }
    solid(x, z, x + 3, z + 3, top, top + 1, X_CARPET);
}
static void coal_cellar(void)
{
    clear();
    P.fog = 40, P.fogc = 0x0c0a12, P.tune = 1, P.par = 90;
    begin(10, 8, 8, 0, "Working Cat", "Three o'clock in the morning. Edwin is up, obviously. And there is a cat flap in the coal cellar that was not there yesterday.");
    /* where he comes in: under the coal hole, with the moon looking down it */
    use(X_WHITEWASH, X_FLAGS, X_BEAMS), room(6, 6, 16, 17, 8, 15);
    use(X_BRICK, X_FLAGS, X_BRICK), room(9, 7, 11, 9, 15, 24), solid(9, 7, 11, 9, 24, 25, X_SKY);
    skyc[0] = .5f, skyc[1] = .7f, skyc[2] = 1.3f, lamp(10, 8, 21, 9, COLD, 1.7f), lamp(10, 8, 14, 7, COLD, .8f);
    solid(6, 13, 9, 17, 8, 10, X_COAL), solid(6, 14, 8, 17, 10, 12, X_COAL), solid(6, 15, 7, 17, 12, 13, X_COAL);
    solid(14, 6, 16, 8, 8, 12, X_CRATE);
    bulb(13, 13.5f, 15, 9, WARM, 1.7f), still(10, 16.85f, 12, 17, 9.5f, 13.5f, X_CLOCK);
    tell(6, 6, 16, 9, 8, 16, "WASD walks, the mouse looks about, the button scratches");
    thing(T_MOUSE, 14, 15, 8, 160, 0), thing(T_TREAT, 7, 13.5f, 10, 0, 0), thing(T_TREAT, 6.6f, 15.8f, 13, 0, 0), thing(T_MILK, 15, 11, 8, 0, 0);
    /* the passage, and the boiler room */
    use(X_BRICK, X_FLAGS, X_BRICK), room(17, 11, 25, 14, 8, 13), door_(16, 11, 17, 13, 8, 0), hole(25, 11, 26, 14, 8, 12);
    bulb(21, 12.5f, 13, 7, WARM, 1.3f);
    thing(T_MOUSE, 22, 12, 8, 192, 0), thing(T_MOUSE, 24, 13, 8, 192, 0);
    use(X_BURNT, X_FLAGS, X_PIPES), hall(26, 6, 44, 24, 8, 18, 3);
    pillar(33, 13, 8, 18, X_STEEL);
    solid(33, 6, 37, 8, 8, 14, X_STEEL), solid(34, 7, 36, 8, 9, 11, X_LAVA), lamp(35, 9, 10, 11, FIRE, 2.2f);
    scratcher(28, 9, 8, 13), thing(T_COLLAR, 29.5f, 10.5f, 14, 0, 0), tell(26, 7, 33, 14, 8, 11, "A scratching post! Walk into the rope and up he goes");
    bulb(30, 19, 18, 11, WARM, 1.5f), bulb(40, 19, 18, 11, WARM, 1.5f), lamp(35, 15, 16, 9, RED_, .9f);
    thing(T_NAILGUN, 35, 11, 8, 0, 0), row_of(T_BONES, 38, 10, 8, 3, 1, 0);
    thing(T_HOUND, 41, 20, 8, 200, 0), thing(T_HOUND, 29, 21, 8, 130, 0), hard(1), thing(T_MOUSE, 41, 10, 8, 200, 0), thing(T_MOUSE, 42, 13, 8, 200, 0), hard(2);
    thing(T_BARREL, 42.5f, 12, 8, 0, 0), thing(T_BARREL, 42.5f, 10.8f, 8, 0, 0), thing(T_SARDINE, 27.2f, 14, 8, 0, 0);
    /* up the steps to the store, where the blue tag is */
    use(X_BRICK, X_PLANKS, X_BEAMS), room(45, 14, 53, 18, 8, 21), hole(44, 14, 45, 18, 8, 13), steps(45, 14, 53, 18, 8, 'e', X_FLAGS);
    room(54, 8, 70, 24, 16, 24), hole(53, 14, 54, 18, 16, 21), bulb(49, 16, 21, 8, WARM, 1.2f);
    bulb(59, 12, 24, 11, WARM, 1.6f), bulb(65, 20, 24, 11, WARM, 1.6f);
    solid(58, 14, 60, 20, 16, 20, X_CRATE), solid(60, 18, 62, 20, 16, 18, X_CRATE), solid(64, 10, 68, 12, 16, 20, X_CRATE), solid(64, 12, 66, 14, 16, 18, X_CRATE);
    thing(T_KEYFISH, 68.5f, 9.5f, 16, 0, 0), lamp(68.5f, 9.5f, 19, 5, 0x40a0ff, 1.5f);
    thing(T_POSTMAN, 67, 15, 16, 190, 0), thing(T_POSTMAN, 63, 22, 16, 160, 0), thing(T_MOUSE, 62, 11, 16, 190, 0), thing(T_MOUSE, 63, 16, 16, 190, 0), thing(T_BONEBOX, 59, 18, 20, 0, 0), thing(T_BONES, 67, 11, 20, 0, 0);
    thing(T_BOX, 56, 22, 16, 0, 0), thing(T_MILK, 69, 22, 16, 0, 0), thing(T_MILK, 68, 23, 16, 0, 0);
    /* a wall that isn't, at the back of the store */
    use(X_PAPER, X_CARPET, X_BEAMS), hidden_room(58, 25, 66, 32, 16, 6, 62, 24, 64, 25, X_BRICK), candles(59, 31, 16), candles(65, 31, 16), thing(T_NINTH, 62, 29, 16, 0, 0), thing(T_BLUNDER, 60, 28, 16, 0, 0);
    /* back across the boilers, the blue door, and the long gallery over the drain */
    use(X_BRICK, X_COBBLES, X_BRICK), room(33, 25, 37, 33, 8, 14), door_(34, 24, 36, 25, 8, 1), torch(33.5f, 29, 8), torch(36.5f, 29, 8);
    use(X_TOMB, X_COBBLES, X_ROCK), hall(24, 34, 48, 52, 8, 20, 4), hole(33, 33, 37, 34, 8, 13);
    use(X_SEWER, X_SLIME, X_ROCK), room(30, 38, 42, 48, 5, 8), solid(35, 38, 37, 48, 7, 8, X_PLANKS), solid(33, 41, 39, 45, 7, 8, X_PLANKS), lamp(31.5f, 43, 7, 9, SICK, 1.6f), lamp(40.5f, 43, 7, 9, SICK, 1.6f);
    steps(39, 46, 42, 48, 5, 'e', X_SEWER);
    torch(25, 40, 8), torch(47, 40, 8), torch(25, 46, 8), torch(47, 46, 8);
    thing(T_HOUND, 27, 48, 8, 128, 0), thing(T_HOUND, 45, 48, 8, 128, 0), hard(1), thing(T_POSTMAN, 36, 50.5f, 8, 128, 0), thing(T_MOUSE, 32, 50, 8, 128, 0), thing(T_MOUSE, 40, 50, 8, 128, 0), thing(T_POSTMAN, 26, 43, 8, 64, 0), hard(2);
    thing(T_BARREL, 29, 50, 8, 0, 0), thing(T_BARREL, 43, 50, 8, 0, 0), row_of(T_BONES, 36, 39, 8, 4, 0, 2.5f), thing(T_SARDINE, 31, 45, 5, 0, 0);
    use(X_TOMB, X_FLAGS, X_TOMB), flap(36, 53, 8);
}
static void drains(void)
{
    clear();
    P.fog = 46, P.fogc = 0x0a140a, P.tune = 2, P.par = 130;
    begin(10, 8, 10, 0, "Tom Sewer", "Everything that goes down the sink comes here to think about it.");
    use(X_SEWER, X_COBBLES, X_SEWER), hall(6, 5, 14, 14, 10, 16, 2), bulb(10, 10, 16, 9, WARM, 1.5f), thing(T_BONES, 7.5f, 8, 10, 0, 0), thing(T_BONES, 12.5f, 8, 10, 0, 0);
    /* the canal */
    use(X_SEWER, X_SLIME, X_BRICK), room(4, 15, 44, 27, 8, 22), solid(4, 15, 44, 18, 8, 10, X_COBBLES), solid(4, 24, 44, 27, 8, 10, X_COBBLES), solid(20, 18, 23, 24, 9, 10, X_GRATE), door_(9, 14, 11, 15, 10, 0);
    for (int x = 8; x < 44; x += 12) torch(x + .5f, 15.6f, 10), torch(x + .5f, 26.4f, 10), lamp(x + 6, 21, 10, 9, SICK, 1.3f);
    pillar(13, 20, 8, 22, X_TOMB), pillar(31, 20, 8, 22, X_TOMB);
    thing(T_MOUSE, 18, 25, 10, 160, 0), thing(T_MOUSE, 16, 26, 10, 160, 0), thing(T_MOUSE, 24, 25, 10, 160, 0), thing(T_POSTMAN, 38, 25.5f, 10, 192, 0), thing(T_POSTMAN, 41, 16.5f, 10, 192, 0), thing(T_HOUND, 34, 16.5f, 10, 192, 0), thing(T_PIGEON, 27, 21, 16, 192, 0), thing(T_PIGEON, 34, 22, 16, 192, 0), hard(1);
    thing(T_SARDINE, 6, 21, 8, 0, 0), thing(T_BONEBOX, 42, 21, 8, 0, 0), thing(T_MILK, 5, 16, 10, 0, 0), thing(T_BARREL, 36, 25, 10, 0, 0);
    use(X_BRICK, X_PLANKS, X_BEAMS), hidden_room(27, 6, 35, 14, 10, 6, 30, 14, 32, 15, X_SEWER), candles(28, 7, 10), candles(34, 7, 10), thing(T_CONE, 31, 9, 10, 0, 0), row_of(T_TREAT, 28, 12, 10, 5, 1.5f, 0);
    /* the pump room, on two floors */
    use(X_STEEL, X_GRATE, X_PIPES), room(45, 15, 53, 18, 10, 15), hole(44, 15, 45, 18, 10, 14), lamp(49, 16.5f, 14, 8, COLD, 1.2f);
    hall(54, 6, 74, 32, 10, 26, 4), hole(53, 15, 54, 18, 10, 14);
    solid(54, 24, 74, 32, 17, 18, X_GRATE), solid(70, 10, 74, 24, 17, 18, X_GRATE), redo(54, 24, 74, 32, 17, 18, X_GRATE);
    lift(58, 21, 61, 24, 10, 8), pillar(63, 14, 10, 17, X_STEEL), solid(63, 14, 66, 17, 10, 11, X_STEEL), thing(T_BLUNDER, 64.5f, 12, 10, 0, 0);
    scratcher(56, 13, 10, 22), thing(T_HAIRBOX, 57.5f, 14.5f, 23, 0, 0);
    lamp(64, 10, 22, 14, COLD, 1.4f), lamp(64, 28, 23, 12, WARM, 1.5f), lamp(58, 27, 14, 9, SICK, 1.3f), lamp(70, 27, 14, 9, SICK, 1.3f), lamp(72, 14, 22, 9, WARM, 1.2f);
    trigger(TR_WAKE, 62, 10, 67, 14, 10, 16, 1, 0);
    thing(T_CUCUMBER, 58, 28, 10, 128, 1), thing(T_CUCUMBER, 70, 28, 10, 128, 1), thing(T_HOUND, 64, 29, 10, 128, 1), thing(T_MOUSE, 61, 12, 10, 64, 1), thing(T_MOUSE, 71, 12, 10, 192, 1), thing(T_CUCUMBER, 64, 26, 10, 128, 1), hard(2);
    thing(T_POSTMAN, 72, 13, 18, 160, 0), thing(T_POSTMAN, 62, 29, 18, 128, 0), thing(T_KEYMOUSE, 72, 29, 18, 0, 0), lamp(72, 29, 21, 5, GOLD_, 1.5f), thing(T_BONEBOX, 72, 11.5f, 18, 0, 0), thing(T_MILK, 56, 30, 18, 0, 0), thing(T_SARDINE, 72, 22, 10, 0, 0), thing(T_BARREL, 60, 8, 10, 0, 0), thing(T_BARREL, 69, 8, 10, 0, 0);
    /* the yellow door: the settling tanks */
    use(X_SEWER, X_COBBLES, X_SEWER), room(7, 28, 11, 37, 10, 15), door_(8, 27, 10, 28, 10, 2), torch(7.5f, 33, 10), torch(10.5f, 33, 10);
    use(X_SEWER, X_COBBLES, X_ROCK), hall(4, 38, 46, 64, 10, 24, 4), hole(7, 37, 11, 38, 10, 14);
    use(X_SEWER, X_SLIME, X_ROCK);
    for (int k = 0; k < 4; k++) room(10 + k % 2 * 17, 42 + k / 2 * 10, 23 + k % 2 * 17, 49 + k / 2 * 10, 6, 10), steps(10 + k % 2 * 17, 42 + k / 2 * 10, 14 + k % 2 * 17, 44 + k / 2 * 10, 6, 'w', X_COBBLES), lamp(18 + k % 2 * 17, 46 + k / 2 * 10, 9, 10, SICK, 1.7f);
    pillar(24, 49, 10, 24, X_TOMB), torch(5, 47, 10), torch(5, 57, 10), torch(45, 47, 10), torch(45, 57, 10), torch(25, 40, 10), torch(25, 62.5f, 10);
    thing(T_VACUUM, 40, 51, 10, 192, 0), thing(T_POSTMAN, 43, 44, 10, 192, 0), thing(T_POSTMAN, 28, 62, 10, 128, 0), thing(T_HOUND, 8, 60, 10, 128, 0), thing(T_HOUND, 25, 57, 10, 128, 0), thing(T_CUCUMBER, 18, 50.5f, 10, 192, 0), thing(T_PIGEON, 34, 56, 16, 192, 0), thing(T_PIGEON, 16, 56, 16, 192, 0), thing(T_VACUUM, 8, 51, 10, 128, 0), hard(2);
    thing(T_BONEBOX, 20, 47, 6, 0, 0), thing(T_MILK, 37, 47, 6, 0, 0), thing(T_MILK, 20, 57, 6, 0, 0), thing(T_HAIRGUN, 37, 57, 6, 0, 0), thing(T_BARREL, 44, 40, 10, 0, 0), thing(T_BARREL, 24, 60, 10, 0, 0);
    use(X_TOMB, X_FLAGS, X_TOMB), flap(24, 65, 10);
}
static void catacombs(void)
{
    clear();
    P.fog = 34, P.fogc = 0x100c0a, P.tune = 3, P.par = 150, ambient[0] = .07f, ambient[1] = .055f;
    begin(40, 5, 8, 0, "Closer to the Bone", "Nine lives each, and here is where they kept the change.");
    use(X_TOMB, X_FLAGS, X_TOMB), room(36, 4, 44, 12, 8, 14), candles(37, 5, 8), candles(43, 5, 8), candles(37, 11, 8), candles(43, 11, 8), thing(T_BONEBOX, 42, 8, 8, 0, 0);
    /* the nave */
    use(X_SKULLS, X_EARTH, X_ROCK), hall(28, 13, 52, 38, 8, 22, 3), door_(39, 12, 41, 13, 8, 0);
    pillar(32, 18, 8, 22, X_BONES), pillar(45, 18, 8, 22, X_BONES), pillar(32, 28, 8, 22, X_BONES), pillar(45, 28, 8, 22, X_BONES);
    solid(35, 33, 45, 38, 8, 9, X_TOMB), solid(36, 34, 44, 38, 9, 10, X_TOMB), solid(37, 35, 43, 38, 10, 11, X_TOMB);
    thing(T_COLUMN, 36, 32, 8, 0, 0), lamp(36, 32, 12, 9, FIRE, 1.5f), thing(T_COLUMN, 44, 32, 8, 0, 0), lamp(44, 32, 12, 9, FIRE, 1.5f), thing(T_COLUMN, 30, 24, 8, 0, 0), lamp(30, 24, 12, 9, FIRE, 1.4f), thing(T_COLUMN, 50, 24, 8, 0, 0), lamp(50, 24, 12, 9, FIRE, 1.4f), lamp(40, 24, 20, 11, 0x9060ff, 1.1f);
    thing(T_CAGE, 40, 24, 13, 0, 0), thing(T_POSTMAN, 38, 36.5f, 11, 128, 0), thing(T_POSTMAN, 42, 36.5f, 11, 128, 0), thing(T_MOUSE, 34, 25, 8, 128, 0), thing(T_MOUSE, 46, 25, 8, 128, 0), thing(T_MOUSE, 40, 29, 8, 128, 0), thing(T_HOUND, 49, 34, 8, 160, 0), thing(T_HOUND, 31, 34, 8, 96, 0), hard(1), thing(T_BONEPILE, 29.5f, 18, 8, 0, 0), thing(T_BONEPILE, 50.5f, 30, 8, 0, 0), thing(T_SARDINE, 40, 15, 8, 0, 0);
    /* west: the little chapel, and what is in it */
    use(X_BONES, X_EARTH, X_ROCK), room(20, 22, 27, 25, 8, 12), hole(27, 22, 28, 25, 8, 12), candles(23, 24.5f, 8), room(4, 14, 19, 34, 8, 16), hole(19, 22, 20, 25, 8, 12);
    solid(6, 22, 9, 26, 8, 10, X_TOMB), thing(T_HAIRGUN, 7.5f, 24, 10, 0, 0), thing(T_HAIRBOX, 7.5f, 25.5f, 10, 0, 0), candles(7, 22.5f, 10), lamp(12, 24, 14, 12, 0x9060ff, 1.4f), candles(5, 15, 8), candles(5, 33, 8), candles(18, 15, 8), candles(18, 33, 8);
    post(10, 17, 8, 16, X_BONES), post(14, 17, 8, 16, X_BONES), post(10, 29, 8, 16, X_BONES), post(14, 29, 8, 16, X_BONES);
    trigger(TR_WAKE, 5, 20, 10, 28, 8, 16, 1, "Something is getting up"), thing(T_KEYFISH, 5, 24, 8, 0, 0), lamp(5, 24, 12, 5, 0x40a0ff, 1.5f);
    thing(T_POSTMAN, 16, 16, 8, 192, 1), thing(T_POSTMAN, 16, 32, 8, 192, 1), thing(T_HOUND, 17, 24, 8, 192, 1), thing(T_POSTMAN, 6, 16, 8, 0, 1), hard(1), thing(T_POSTMAN, 6, 32, 8, 128, 1), hard(2);
    use(X_SKULLS, X_CARPET, X_TOMB), hidden_room(6, 36, 14, 42, 8, 6, 9, 34, 11, 36, X_BONES), candles(7, 41, 8), candles(13, 41, 8), thing(T_SOUL, 8, 39, 8, 0, 0), thing(T_CONE, 10, 40, 8, 0, 0), thing(T_NINTH, 12, 39, 8, 0, 0);
    /* east, behind the blue door: the broken stair, down to where it is warm */
    use(X_ROCK, X_EARTH, X_ROCK), room(53, 21, 60, 25, 8, 14), door_(52, 22, 53, 24, 8, 1), candles(56, 24.4f, 8);
    use(X_ROCK, X_CRACKS, X_ROCK), hall(61, 12, 76, 36, 2, 18, 3), hole(60, 21, 61, 25, 8, 13), steps(61, 21, 67, 25, 2, 'w', X_TOMB);
    use(X_ROCK, X_LAVA, X_ROCK), room(69, 15, 75, 33, 1, 2), solid(69, 20, 75, 22, 1, 2, X_TOMB), solid(71, 26, 73, 33, 1, 2, X_TOMB), solid(71, 21, 73, 26, 1, 2, X_TOMB), lamp(72, 18, 4, 11, FIRE, 1.8f), lamp(72, 30, 4, 11, FIRE, 1.8f), lamp(64, 32, 8, 8, FIRE, 1);
    solid(70, 33, 74, 36, 2, 4, X_TOMB), thing(T_KEYBIRD, 72, 34.5f, 4, 0, 0), lamp(72, 34, 7, 5, RED_, 1.5f), thing(T_VACUUM, 65, 32, 2, 128, 0), thing(T_CUCUMBER, 72, 24, 2, 192, 0), thing(T_CUCUMBER, 65, 15, 2, 64, 0), thing(T_POSTMAN, 73, 15, 2, 192, 0), thing(T_PIGEON, 71, 20, 10, 192, 0), thing(T_PIGEON, 71, 28, 10, 192, 0), hard(1), thing(T_BONEBOX, 63, 34, 2, 0, 0), thing(T_MILK, 63, 14, 2, 0, 0), thing(T_HAIR, 66, 34, 2, 0, 0);
    /* behind the altar */
    use(X_TOMB, X_FLAGS, X_TOMB), room(38, 39, 42, 45, 11, 16), door_(39, 38, 41, 39, 11, 3), candles(38.6f, 42, 11), candles(41.4f, 42, 11);
    use(X_BONES, X_EARTH, X_ROCK), hall(22, 46, 58, 68, 4, 22, 5), hole(38, 45, 42, 46, 11, 15), solid(38, 46, 42, 48, 4, 11, X_TOMB), steps(38, 48, 42, 55, 4, 's', X_TOMB);
    for (int k = 0; k < 4; k++) pillar(26 + k % 2 * 25, 51 + k / 2 * 10, 4, 22, X_SKULLS);
    thing(T_COLUMN, 32, 56, 4, 0, 0), lamp(32, 56, 9, 11, FIRE, 1.6f), thing(T_COLUMN, 48, 56, 4, 0, 0), lamp(48, 56, 9, 11, FIRE, 1.6f), lamp(40, 62, 14, 13, 0x9060ff, 1.4f), lamp(27, 58, 12, 9, 0x9060ff, 1), lamp(53, 58, 12, 9, 0x9060ff, 1);
    trigger(TR_WAKE, 30, 55, 50, 60, 4, 10, 2, "They would like their lives back"), thing(T_HAIRBOX, 28, 48, 4, 0, 0), thing(T_BONEBOX, 52, 48, 4, 0, 0), thing(T_SARDINE, 36, 50, 4, 0, 0), thing(T_SARDINE, 44, 50, 4, 0, 0), thing(T_COLLAR, 40, 57, 4, 0, 0);
    row_of(T_POSTMAN, 34, 65, 4, 4, 4, 0), P.thing[P.nthing - 1].tag = P.thing[P.nthing - 2].tag = P.thing[P.nthing - 3].tag = P.thing[P.nthing - 4].tag = 2;
    thing(T_HOUND, 25, 57, 4, 64, 2), thing(T_HOUND, 55, 57, 4, 192, 2), thing(T_VACUUM, 40, 64, 4, 128, 2), hard(1), thing(T_HOUND, 25, 60, 4, 64, 2), hard(2), thing(T_GROOMER, 40, 66, 4, 128, 2), hard(3);
    use(X_TOMB, X_FLAGS, X_TOMB), flap(40, 69, 4), P.mover[P.nmover - 1].y0 += 0, gate(39, 68, 41, 69, 4, 2);
}
static void kennel(int x, int z, int y)         /* six metres by eight, its door to the south */
{
    solid(x, z, x + 7, z + 8, y, y + 7, X_KENNEL), solid(x + 1, z, x + 6, z + 8, y + 7, y + 8, X_SLATES), solid(x + 2, z, x + 5, z + 8, y + 8, y + 9, X_SLATES);
    hole(x + 1, z + 1, x + 6, z + 7, y, y + 6), hole(x + 2, z, x + 5, z + 1, y, y + 5);
    redo(x + 1, z + 1, x + 6, z + 7, y - 1, y, X_STRAW), lamp(x + 3.5f, z + 5, y + 5, 8, FIRE, 1.4f), thing(T_BOWL, x + 1.8f, z + 6, y, 0, 0);
}
static void kennels(void)
{
    clear();
    P.fog = 62, P.fogc = 0x2a1218, P.tune = 4, P.par = 160, P.sky = 1, ambient[0] = .10f, ambient[1] = .06f, ambient[2] = .08f, sunc[0] = .75f, sunc[1] = .38f, sunc[2] = .30f, skyc[0] = .55f, skyc[1] = .25f, skyc[2] = .28f;
    begin(40, 7, 8, 0, "Fly by Bite", "Beware of the dog. Beware of that one as well. And him.");
    use(X_ROCK, X_EARTH, X_ROCK), room(36, 4, 44, 14, 8, 13), torch(37, 10, 8), torch(43, 10, 8), thing(T_BONEBOX, 38, 6, 8, 0, 0), thing(T_HAIR, 42, 6, 8, 0, 0);
    use(X_ROCK, X_COBBLES, X_SKY), room(6, 15, 74, 72, 8, 30), hole(37, 14, 43, 15, 8, 13);
    kennel(10, 24, 8), kennel(22, 24, 8), kennel(51, 24, 8), kennel(63, 24, 8), kennel(10, 42, 8), kennel(63, 42, 8);
    solid(6, 36, 30, 37, 8, 12, X_KENNEL), solid(50, 36, 74, 37, 8, 12, X_KENNEL), hole(16, 36, 20, 37, 8, 12), hole(60, 36, 64, 37, 8, 12);
    for (int k = 0; k < 6; k++) { static const int at[6][2] = { { 13, 28 }, { 25, 28 }, { 54, 28 }, { 66, 28 }, { 13, 46 }, { 66, 46 } }; thing(T_HOUND, at[k][0] + .5f, at[k][1], 8, 128, 0); }
    /* the bone hill in the middle, with a tag on the top */
    solid(33, 27, 47, 39, 8, 9, X_BONES), solid(34, 28, 46, 38, 9, 10, X_BONES), solid(35, 29, 45, 37, 10, 11, X_BONES), solid(36, 30, 44, 36, 11, 12, X_BONES), solid(37, 31, 43, 35, 12, 13, X_BONES), solid(38, 32, 42, 34, 13, 14, X_BONES);
    thing(T_KEYMOUSE, 40, 33, 14, 0, 0), lamp(40, 33, 17, 8, GOLD_, 1.6f), trigger(TR_WAKE, 38, 32, 42, 34, 14, 18, 1, "They have smelt you");
    thing(T_HOUND, 31, 22, 8, 64, 1), thing(T_HOUND, 49, 22, 8, 192, 1), thing(T_HOUND, 31, 40, 8, 64, 1), hard(1), thing(T_HOUND, 49, 40, 8, 192, 1), hard(2), thing(T_PIGEON, 34, 20, 16, 0, 1), thing(T_PIGEON, 46, 20, 16, 0, 1), thing(T_PIGEON, 40, 46, 16, 128, 1);
    /* the moat, and the big kennel beyond it */
    use(X_ROCK, X_LAVA, X_SKY), room(6, 52, 74, 58, 5, 8), solid(38, 52, 42, 58, 7, 8, X_PLANKS), lamp(20, 55, 8, 13, FIRE, 1.7f), lamp(60, 55, 8, 13, FIRE, 1.7f), lamp(32, 55, 8, 9, FIRE, 1.3f), lamp(48, 55, 8, 9, FIRE, 1.3f);
    steps(10, 53, 14, 56, 5, 'w', X_ROCK), solid(26, 61, 54, 71, 8, 22, X_KENNEL), solid(28, 61, 52, 71, 22, 24, X_SLATES), solid(32, 61, 48, 71, 24, 26, X_SLATES), hole(27, 62, 53, 70, 8, 18), redo(27, 62, 53, 70, 7, 8, X_STRAW), door_(39, 61, 41, 62, 8, 2);
    torch(37, 60, 8), torch(43, 60, 8), bulb(33, 66, 18, 11, WARM, 1.7f), bulb(47, 66, 18, 11, WARM, 1.7f);
    solid(32, 62, 33, 67, 8, 13, X_KENNEL), solid(47, 65, 48, 70, 8, 13, X_KENNEL);
    thing(T_GROOMER, 40, 68, 8, 128, 0), thing(T_HOUND, 30, 64, 8, 64, 0), thing(T_HOUND, 50, 68, 8, 192, 0), thing(T_POSTMAN, 36, 57, 8, 128, 0), hard(2), thing(T_KEYBIRD, 51, 63.5f, 8, 0, 0), thing(T_CONE, 29, 68, 8, 0, 0);
    thing(T_POSTMAN, 24, 60, 8, 128, 0), thing(T_POSTMAN, 56, 60, 8, 128, 0), thing(T_CUCUMBER, 12, 62, 8, 128, 0), thing(T_CUCUMBER, 68, 62, 8, 128, 0), thing(T_CUCUMBER, 20, 50, 8, 128, 0), thing(T_VACUUM, 30, 47, 8, 128, 0), thing(T_VACUUM, 51, 47, 8, 128, 0), hard(1);
    scratcher(14, 65, 8, 26), thing(T_SOUL, 15.5f, 66.5f, 27, 0, 0), scratcher(62, 65, 8, 21), thing(T_CELLBOX, 63.5f, 66.5f, 22, 0, 0);
    row_of(T_BONES, 24, 28, 8, 3, 1, 0), thing(T_SARDINE, 54.5f, 30, 8, 0, 0), thing(T_SARDINE, 13, 48, 8, 0, 0), thing(T_HAIRBOX, 66.5f, 30, 8, 0, 0), thing(T_BONEBOX, 66.5f, 48, 8, 0, 0), thing(T_MILK, 9, 18, 8, 0, 0), thing(T_MILK, 71, 18, 8, 0, 0), thing(T_BARREL, 29, 38, 8, 0, 0), thing(T_BARREL, 51, 38, 8, 0, 0), thing(T_BARREL, 22, 62, 8, 0, 0), thing(T_BONEPILE, 8, 38.5f, 8, 0, 0), thing(T_BONEPILE, 72, 38.5f, 8, 0, 0);
    for (int k = 0; k < 4; k++) torch(k & 1 ? 72.5f : 7.5f, k & 2 ? 49 : 20, 8);
    use(X_BURNT, X_STRAW, X_BEAMS), hidden_room(2, 26, 5, 34, 8, 6, 5, 29, 6, 31, X_ROCK), candles(3, 27, 8), thing(T_NINTH, 3.5f, 30, 8, 0, 0), thing(T_CATNIP, 3.5f, 28, 8, 0, 0), still(2.5f, 33.85f, 4.5f, 34, 8, 12, X_FLAP), lamp(3.5f, 33, 10, 6, 0x50ff90, 1.8f), tell(2, 29, 5, 32, 8, 12, "This flap smells of home"), finish_to(2, 33, 5, 34, 8, 12, 10);
    /* the way out is behind the big kennel, by the red door */
    use(X_TOMB, X_FLAGS, X_TOMB), flap(40, 72, 8), room(38, 71, 42, 72, 8, 13), solid(38, 71, 42, 72, 8, 13, X_ROCK), door_(39, 70, 41, 71, 8, 3), hole(39, 71, 41, 72, 8, 12);
}
static void waiting_room(void)
{
    clear();
    P.fog = 60, P.fogc = 0x182024, P.tune = 5, P.par = 170, ambient[0] = ambient[1] = ambient[2] = .10f;
    begin(40, 7, 8, 0, "Distant Early Worming", "The Vet will see you now. You will wish he hadn't.");
    use(X_VETLINE, X_LINO, X_VET), room(28, 5, 52, 21, 8, 14);
    for (int x = 32; x < 52; x += 8) solid(x, 9, x + 2, 11, 14, 15, X_LAMP), lamp(x + 1, 10, 13.4f, 10, WHITE_, 1.25f), solid(x, 16, x + 2, 18, 14, 15, X_LAMP), lamp(x + 1, 17, 13.4f, 10, WHITE_, 1.25f);
    row_of(T_CHAIR, 30, 6, 8, 4, 1.2f, 0), row_of(T_CHAIR, 46, 6, 8, 4, 1.2f, 0), thing(T_PLANT, 29, 20, 8, 0, 0), thing(T_PLANT, 51, 20, 8, 0, 0), solid(36, 16, 44, 18, 8, 10, X_PLANKS), still(38, 20.9f, 40, 21, 9, 13, X_POSTER), still(32, 20.9f, 34, 21, 9, 13, X_POSTER);
    thing(T_POSTMAN, 40, 19.5f, 8, 128, 0), thing(T_MOUSE, 32, 13, 8, 64, 0), thing(T_MOUSE, 48, 13, 8, 192, 0), thing(T_MOUSE, 47, 15, 8, 192, 0), thing(T_BONEBOX, 38, 17, 10, 0, 0), thing(T_MILK, 42, 17, 10, 0, 0), tell(28, 5, 52, 12, 8, 14, "Now serving: number nine");
    /* the corridor round, and the rooms off it */
    room(43, 22, 47, 42, 8, 14), door_(44, 21, 46, 22, 8, 0), room(16, 28, 42, 32, 8, 14), hole(42, 28, 43, 32, 8, 13), room(48, 28, 68, 32, 8, 14), hole(47, 28, 48, 32, 8, 13);
    for (int x = 20; x < 68; x += 8) if (x != 44) solid(x, 29, x + 2, 31, 14, 15, X_LAMP), lamp(x + 1, 30, 13.4f, 8, WHITE_, x == 28 ? .5f : 1.1f);
    lamp(45, 25, 13, 7, WHITE_, 1), lamp(45, 38, 13, 7, RED_, 1.2f);
    thing(T_POSTMAN, 30, 30, 8, 64, 0), thing(T_HOUND, 20, 30, 8, 64, 0), thing(T_HOUND, 62, 30, 8, 192, 0), thing(T_CUCUMBER, 66, 30, 8, 192, 0), thing(T_CUCUMBER, 18, 29, 8, 64, 0), hard(1);
    struct { int x, z; } r[4] = { { 16, 16 }, { 16, 33 }, { 56, 16 }, { 56, 33 } };
    for (int k = 0; k < 4; k++) {
        int x = r[k].x, z = r[k].z;
        use(X_VET, X_LINO, X_VET), room(x, z, x + 12, z + 11, 8, 14), door_(x + 5, k & 1 ? z - 1 : z + 11, x + 7, k & 1 ? z : z + 12, 8, k == 3 ? 2 : 0);
        solid(x + 4, z + 4, x + 8, z + 6, 8, 10, X_STEEL), solid(x + 5, z + 4, x + 7, z + 6, 14, 15, X_LAMP), lamp(x + 6, z + 5, 13.4f, 11, k == 3 ? RED_ : WHITE_, 1.5f), thing(T_CAGE, x + 1.5f, z + 1.5f, 11, 0, 0);
    }
    thing(T_LASER, 22, 21, 10, 0, 0), thing(T_CELLBOX, 20.5f, 21, 10, 0, 0), trigger(TR_WAKE, 19, 19, 25, 24, 8, 13, 1, 0), thing(T_VACUUM, 26, 25, 8, 160, 1), thing(T_VACUUM, 18, 18, 8, 64, 1), hard(1);
    thing(T_KEYMOUSE, 22, 41, 8, 0, 0), lamp(22, 41, 11, 5, GOLD_, 1.4f), thing(T_GROOMER, 22, 40, 8, 128, 0), thing(T_COLLAR, 26.5f, 42.5f, 8, 0, 0), thing(T_SARDINE, 17.5f, 42.5f, 8, 0, 0);
    thing(T_PIGEON, 60, 20, 11, 128, 0), thing(T_PIGEON, 64, 20, 11, 128, 0), thing(T_PIGEON, 62, 24, 11, 128, 0), thing(T_HAIRBOX, 62, 21, 10, 0, 0), thing(T_CELL, 66, 18, 8, 0, 0), thing(T_CELL, 58, 18, 8, 0, 0);
    thing(T_KEYBIRD, 62, 38, 10, 0, 0), thing(T_CUCUMBER, 58, 42, 8, 128, 0), thing(T_CUCUMBER, 66, 42, 8, 128, 0), thing(T_GROOMER, 62, 42, 8, 128, 0), hard(2), thing(T_CONE, 66, 36, 8, 0, 0), thing(T_SOUL, 58, 36, 8, 0, 0);
    use(X_STEEL, X_GRATE, X_STEEL), hidden_room(70, 34, 76, 42, 8, 6, 68, 37, 70, 39, X_VET), lamp(73, 38, 12, 8, PINK_, 1.5f), thing(T_NINTH, 73, 40, 8, 0, 0), thing(T_CATNIP, 73, 36, 8, 0, 0), thing(T_CELLBOX, 74.5f, 38, 8, 0, 0);
    /* the operating theatre */
    use(X_VETLINE, X_LINO, X_STEEL), hall(30, 44, 62, 71, 8, 26, 6), room(43, 42, 47, 43, 8, 14), door_(44, 43, 46, 44, 8, 3);
    solid(44, 56, 48, 59, 8, 10, X_STEEL), solid(43, 55, 49, 60, 26, 27, X_LAMP), lamp(46, 57.5f, 24, 17, WHITE_, 2.0f), lamp(35, 50, 16, 11, SICK, 1.1f), lamp(57, 50, 16, 11, SICK, 1.1f), lamp(35, 65, 16, 11, SICK, 1.1f), lamp(57, 65, 16, 11, SICK, 1.1f);
    for (int k = 0; k < 4; k++) pillar(36 + k % 2 * 17, 51 + k / 2 * 11, 8, 26, X_STEEL);
    trigger(TR_WAKE, 40, 46, 52, 50, 8, 14, 3, "The Vet will see you now"), thing(T_VET, 46, 66, 8, 128, 3), row_of(T_MOUSE, 40, 68, 8, 4, 4, 0), hard(0);
    for (int k = 1; k <= 4; k++) P.thing[P.nthing - k].tag = 3;
    thing(T_HAIRBOX, 33, 57, 8, 0, 0), thing(T_BONEBOX, 59, 57, 8, 0, 0), thing(T_CELLBOX, 46, 69.5f, 8, 0, 0), thing(T_SARDINE, 33, 60, 8, 0, 0), thing(T_SARDINE, 59, 60, 8, 0, 0), thing(T_SARDINE, 40, 46, 8, 0, 0), thing(T_CONE, 52, 46, 8, 0, 0), thing(T_CELL, 46, 53, 8, 0, 0), thing(T_SOUL, 46, 57.5f, 10, 0, 0);
    use(X_VET, X_FLAGS, X_VET), flap(46, 72, 8), gate(45, 71, 47, 72, 8, 3);
}
static void dust_works(void)
{
    clear();
    P.fog = 40, P.fogc = 0x201c26, P.tune = 6, P.par = 180;
    begin(8, 8, 12, 64, "Vacuum Trails", "All the dust in the world has to come from somewhere.");
    use(X_STEEL, X_GRATE, X_PIPES), room(5, 5, 15, 13, 12, 18), bulb(10, 9, 18, 9, WARM, 1.6f), thing(T_CELL, 8, 12, 12, 0, 0), thing(T_BONEBOX, 12, 6.5f, 12, 0, 0);
    /* the stampers */
    room(16, 7, 40, 11, 12, 17), door_(15, 8, 16, 10, 12, 0);
    for (int k = 0; k < 3; k++) { int x = 20 + k * 7; hole(x, 7, x + 2, 11, 17, 21), mover(MV_CRUSHER, x, 7, x + 2, 11, 12, 16, 4, 0, X_STEEL, 0), P.mover[P.nmover - 1].speed = 9, P.mover[P.nmover - 1].wait = 100, lamp(x + 3.5f, 9, 16, 7, RED_, 1.4f); }
    thing(T_MOUSE, 26, 9, 12, 192, 0), thing(T_MOUSE, 32, 9, 12, 192, 0), thing(T_MOUSE, 38, 8, 12, 192, 0), thing(T_MOUSE, 38, 10, 12, 192, 0);
    /* the great hall: dust below, a gangway above */
    use(X_BRICK, X_DUST, X_PIPES), hall(41, 5, 75, 39, 6, 28, 5), hole(40, 7, 41, 11, 12, 17);
    solid(41, 5, 46, 39, 11, 12, X_GRATE), solid(41, 34, 75, 39, 11, 12, X_GRATE), solid(70, 14, 75, 39, 11, 12, X_GRATE), steps(46, 8, 52, 12, 6, 'w', X_STEEL);
    solid(56, 18, 64, 26, 6, 9, X_STEEL), solid(57, 19, 63, 25, 8, 9, X_LAVA), lamp(60, 22, 12, 15, FIRE, 2.0f), pillar(50, 14, 6, 28, X_STEEL), pillar(66, 14, 6, 28, X_STEEL), pillar(50, 28, 6, 28, X_STEEL), pillar(66, 28, 6, 28, X_STEEL);
    scratcher(57, 12, 6, 24), thing(T_HAIRBOX, 58.5f, 13.5f, 25, 0, 0);
    lamp(44, 20, 20, 12, WARM, 1.1f), lamp(60, 36, 20, 12, WARM, 1.2f), lamp(72, 24, 20, 12, WARM, 1.1f), lamp(60, 9, 14, 11, COLD, 1.1f);
    thing(T_VACUUM, 60, 30, 6, 128, 0), thing(T_VACUUM, 67, 22, 6, 192, 0), thing(T_VACUUM, 53, 22, 6, 192, 0), hard(1), thing(T_CUCUMBER, 54, 9, 6, 192, 0), thing(T_CUCUMBER, 66, 10, 6, 192, 0), thing(T_POSTMAN, 50, 36, 12, 128, 0), thing(T_POSTMAN, 72.5f, 20, 12, 192, 0), thing(T_GROOMER, 72, 35, 12, 192, 0);
    thing(T_KEYFISH, 72.5f, 16, 12, 0, 0), lamp(72.5f, 16, 15, 5, 0x40a0ff, 1.5f), thing(T_CELLBOX, 60, 32, 6, 0, 0), thing(T_SARDINE, 72, 12, 6, 0, 0), thing(T_MILK, 48, 32, 6, 0, 0), thing(T_BARREL, 55, 28, 6, 0, 0), thing(T_BARREL, 56, 29, 6, 0, 0), thing(T_BARREL, 66, 34, 6, 0, 0), thing(T_HAIR, 48, 24, 6, 0, 0);
    lift(47, 34, 50, 37, 6, 6), hole(47, 34, 50, 37, 7, 13);
    /* the blue door: the bag room */
    use(X_STEEL, X_GRATE, X_PIPES), room(30, 35, 40, 38, 12, 17), hole(40, 35, 46, 38, 12, 17), bulb(35, 36.5f, 17, 8, WARM, 1.3f), door_(29, 35, 30, 37, 12, 1);
    use(X_DUST, X_DUST, X_DUST), hall(6, 22, 29, 48, 12, 24, 4), lamp(12, 28, 20, 13, PINK_, 1.1f), lamp(22, 42, 20, 13, PINK_, 1.1f), lamp(12, 42, 16, 10, WARM, 1.2f), lamp(23, 28, 16, 10, WARM, 1.2f);
    solid(10, 30, 14, 34, 12, 14, X_DUST), solid(11, 31, 13, 33, 14, 15, X_DUST), solid(19, 36, 24, 40, 12, 14, X_DUST), pillar(16, 33, 12, 24, X_STEEL);
    trigger(TR_WAKE, 16, 26, 27, 46, 12, 18, 1, "Ooh, it's got in the bag"), thing(T_VACUUM, 8, 35, 12, 64, 1), thing(T_VACUUM, 17, 46, 12, 128, 1), thing(T_GROOMER, 9, 44, 12, 64, 1), thing(T_CUCUMBER, 10, 26, 12, 64, 1), thing(T_CUCUMBER, 26, 45, 12, 192, 1), thing(T_VACUUM, 24, 24, 12, 128, 1), hard(2);
    thing(T_HAIRBOX, 12, 32, 15, 0, 0), thing(T_CELLBOX, 21, 38, 14, 0, 0), thing(T_COLLAR, 8, 28, 12, 0, 0), thing(T_SARDINE, 14, 46, 12, 0, 0), thing(T_SARDINE, 20, 24, 12, 0, 0);
    use(X_STEEL, X_CARPET, X_STEEL), hidden_room(8, 14, 18, 20, 12, 6, 12, 20, 14, 22, X_DUST), lamp(13, 17, 17, 8, GOLD_, 1.5f), thing(T_NINTH, 10, 17, 12, 0, 0), thing(T_TAILS, 13, 16, 12, 0, 0), thing(T_CONE, 16, 17, 12, 0, 0);
    /* the furnace */
    use(X_STEEL, X_GRATE, X_STEEL), room(14, 49, 18, 56, 12, 17), gate(15, 48, 17, 49, 12, 1), lamp(16, 53, 16, 7, RED_, 1.3f);
    use(X_BURNT, X_CRACKS, X_ROCK), hall(10, 57, 50, 73, 12, 26, 4), hole(14, 56, 18, 57, 12, 16);
    use(X_ROCK, X_LAVA, X_ROCK), room(20, 57, 26, 73, 9, 12), solid(20, 63, 26, 66, 11, 12, X_GRATE), room(34, 57, 40, 73, 9, 12), solid(34, 59, 40, 61, 11, 12, X_GRATE), solid(34, 69, 40, 71, 11, 12, X_GRATE), lamp(23, 65, 13, 13, FIRE, 2), lamp(37, 65, 13, 13, FIRE, 2), lamp(46, 65, 22, 10, WARM, 1);
    thing(T_GROOMER, 30, 70, 12, 192, 0), thing(T_VACUUM, 30, 60, 12, 192, 0), thing(T_POSTMAN, 44, 60, 12, 192, 0), thing(T_POSTMAN, 44, 70, 12, 192, 0), thing(T_PIGEON, 37, 65, 18, 192, 0), thing(T_PIGEON, 23, 68, 18, 192, 0), thing(T_GROOMER, 46, 65, 12, 192, 0), hard(2);
    thing(T_SARDINE, 30, 65, 12, 0, 0), thing(T_CELL, 28, 72, 12, 0, 0), thing(T_CELL, 32, 58, 12, 0, 0), thing(T_BONEBOX, 30, 58, 12, 0, 0), thing(T_BARREL, 42, 65, 12, 0, 0);
    use(X_TOMB, X_FLAGS, X_TOMB), room(51, 63, 58, 67, 12, 17), hole(50, 64, 51, 66, 12, 16), torch(52, 66.4f, 12), flap(56, 68, 12);
}
static void bath_house(void)
{
    clear();
    P.fog = 52, P.fogc = 0x3a2c38, P.tune = 7, P.par = 180, ambient[0] = .09f, ambient[1] = .07f, ambient[2] = .10f;
    begin(40, 7, 10, 0, "Purrmanent Waves", "A bath house. There is no worse place. Ask any cat.");
    use(X_MARBLE, X_MARBLE, X_BATH), room(34, 4, 46, 14, 10, 18), lamp(40, 9, 17, 11, 0xffe8e0, 0.9f), thing(T_PLANT, 35, 5, 10, 0, 0), thing(T_PLANT, 45, 5, 10, 0, 0), thing(T_BONEBOX, 36, 12, 10, 0, 0), thing(T_CELL, 44, 12, 10, 0, 0);
    /* the great bath */
    use(X_BATH, X_MARBLE, X_MARBLE), hall(18, 15, 62, 47, 10, 30, 5), door_(39, 14, 41, 15, 10, 0);
    use(X_BATH, X_WATER, X_MARBLE), room(28, 23, 52, 39, 7, 10), steps(28, 23, 31, 27, 7, 'w', X_MARBLE), steps(49, 35, 52, 39, 7, 'e', X_MARBLE), solid(37, 28, 43, 34, 7, 10, X_MARBLE), solid(38, 29, 42, 33, 10, 11, X_MARBLE);
    for (int k = 0; k < 4; k++) pillar(23 + k % 2 * 31, 21 + k / 2 * 17, 10, 30, X_MARBLE), lamp(k & 1 ? 57 : 23, k & 2 ? 43 : 19, 22, 12, PINK_, 1.2f);
    scratcher(55, 25, 10, 25), thing(T_CATNIP, 56.5f, 26.5f, 26, 0, 0);
    lamp(40, 31, 26, 18, 0xffd0e0, 1.1f), lamp(32, 31, 9, 9, 0x60d0ff, 1.5f), lamp(48, 31, 9, 9, 0x60d0ff, 1.5f);
    thing(T_KEYFISH, 40, 31, 11, 0, 0), trigger(TR_WAKE, 38, 29, 42, 33, 11, 16, 1, "Bath time!"), thing(T_GROOMER, 23, 31, 10, 64, 1), thing(T_GROOMER, 57, 31, 10, 192, 1), thing(T_CUCUMBER, 40, 18, 10, 0, 1), thing(T_CUCUMBER, 40, 44, 10, 128, 1), thing(T_HOUND, 21, 20, 10, 32, 1), hard(1), thing(T_HOUND, 59, 42, 10, 160, 1), hard(2);
    thing(T_PIGEON, 34, 24, 20, 128, 0), thing(T_PIGEON, 46, 24, 20, 128, 0), thing(T_POSTMAN, 32, 44, 10, 128, 0), thing(T_POSTMAN, 48, 44, 10, 128, 0), thing(T_SARDINE, 34, 37, 7, 0, 0), thing(T_HAIR, 46, 25, 7, 0, 0), thing(T_MILK, 20, 40, 10, 0, 0), thing(T_MILK, 60, 22, 10, 0, 0);
    /* west: the hot rooms */
    use(X_REDTILE, X_CRACKS, X_REDTILE), hall(4, 22, 16, 42, 10, 18, 3), hole(16, 30, 18, 33, 10, 14), lamp(10, 27, 15, 11, FIRE, 1.7f), lamp(10, 37, 15, 11, FIRE, 1.7f), solid(8, 30, 12, 34, 10, 12, X_ROCK), solid(9, 31, 11, 33, 11, 12, X_LAVA), lamp(10, 32, 14, 7, FIRE, 1.2f);
    thing(T_VACUUM, 7, 38, 10, 64, 0), thing(T_CUCUMBER, 7, 25, 10, 64, 0), thing(T_CUCUMBER, 13, 25, 10, 64, 0), thing(T_CELLBOX, 6, 32, 10, 0, 0), thing(T_CONE, 10, 40.5f, 10, 0, 0), thing(T_HAIRBOX, 10, 23.5f, 10, 0, 0);
    use(X_BATH, X_CARPET, X_BATH), hidden_room(5, 44, 15, 51, 10, 6, 9, 42, 11, 44, X_REDTILE), lamp(10, 48, 14, 8, GOLD_, 1.5f), thing(T_NINTH, 7, 48, 10, 0, 0), thing(T_CATNIP, 13, 48, 10, 0, 0), thing(T_SOUL, 10, 49.5f, 10, 0, 0);
    /* east, by the blue door: the diving tower */
    use(X_BATH, X_WATER, X_MARBLE), hall(64, 18, 77, 44, 6, 30, 3), solid(64, 26, 77, 31, 6, 10, X_MARBLE), door_(62, 28, 64, 30, 10, 1), P.mover[P.nmover - 1].z0 = 28 * 256, P.mover[P.nmover - 1].z1 = 30 * 256, P.mover[P.nmover - 1].x0 = 62 * 256 + 200, P.mover[P.nmover - 1].x1 = 63 * 256 + 56;
    lift(72, 27, 75, 30, 10, 12), solid(68, 32, 76, 36, 21, 22, X_MARBLE), solid(72, 30, 75, 32, 21, 22, X_MARBLE), thing(T_TAILS, 70, 34, 22, 0, 0), thing(T_SOUL, 74, 34, 22, 0, 0), thing(T_KEYBIRD, 72, 35, 22, 0, 0), lamp(72, 34, 26, 10, 0xc080ff, 1.6f), lamp(70, 22, 12, 11, 0x60d0ff, 1.5f), lamp(70, 38, 12, 11, 0x60d0ff, 1.5f);
    thing(T_GROOMER, 70, 28, 10, 192, 0), thing(T_PIGEON, 70, 22, 16, 192, 0), thing(T_PIGEON, 70, 38, 16, 192, 0), thing(T_PIGEON, 68, 40, 20, 192, 0), hard(1), thing(T_SARDINE, 66, 40, 6, 0, 0), thing(T_CELL, 74, 21, 6, 0, 0), steps(65, 31, 68, 35, 6, 's', X_MARBLE), steps(65, 22, 68, 26, 6, 'n', X_MARBLE);
    /* north, by the red door: the parlour */
    use(X_BATH, X_CARPET, X_MARBLE), room(38, 48, 42, 53, 10, 16), door_(39, 47, 41, 48, 10, 3), lamp(40, 50.5f, 15, 7, PINK_, 1.4f);
    use(X_BATH, X_REDTILE, X_MARBLE), hall(20, 54, 60, 71, 10, 24, 4), hole(38, 53, 42, 54, 10, 15);
    for (int x = 25; x < 58; x += 10) solid(x, 60, x + 2, 64, 10, 12, X_MARBLE), lamp(x + 1, 62, 20, 11, x % 20 == 5 ? PINK_ : 0xb0a0ff, 1.4f);
    trigger(TR_WAKE, 34, 55, 46, 60, 10, 16, 2, "A little off the ears?"), thing(T_GROOMER, 30, 68, 10, 128, 2), thing(T_GROOMER, 50, 68, 10, 128, 2), thing(T_GROOMER, 40, 69, 10, 128, 2), hard(1), thing(T_VACUUM, 23, 62, 10, 64, 2), thing(T_VACUUM, 58.6f, 62, 10, 192, 2), thing(T_CUCUMBER, 34, 68, 10, 128, 2), thing(T_CUCUMBER, 46, 68, 10, 128, 2), hard(1);
    thing(T_SARDINE, 26, 57, 10, 0, 0), thing(T_SARDINE, 54, 57, 10, 0, 0), thing(T_BONEBOX, 30, 56, 10, 0, 0), thing(T_HAIRBOX, 50, 56, 10, 0, 0), thing(T_CELLBOX, 40, 66, 10, 0, 0), thing(T_COLLAR, 40, 57, 10, 0, 0);
    use(X_TOMB, X_FLAGS, X_TOMB), flap(40, 72, 10), gate(39, 71, 41, 72, 10, 2);
}
static void house(int x0, int z0, int x1, int z1, int high, int side)   /* side: z of its front, for the windows and the door */
{
    solid(x0, z0, x1, z1, 8, 8 + high, X_BURNT), solid(x0, z0, x1, z1, 8 + high, 9 + high, X_SLATES);
    for (int x = (x0 | 1) + 1; x + 2 < x1; x += 4) for (int y = 12; y + 4 <= 8 + high; y += 8) { redo(x, side, x + 2, side + 1, y, y + 4, X_WINDOW), lamp(x + 1, side < z0 + 1 ? side - 1.2f : side + 2.2f, y + 2, 7, FIRE, .8f); }
}
static void brimstone_row(void)
{
    clear();
    P.fog = 70, P.fogc = 0x301410, P.tune = 8, P.par = 200, P.sky = 2, ambient[0] = .13f, ambient[1] = .08f, ambient[2] = .11f, sunc[0] = .5f, sunc[1] = .22f, sunc[2] = .2f, skyc[0] = .7f, skyc[1] = .28f, skyc[2] = .22f, sund[0] = -.6f, sund[1] = .5f, sund[2] = -.35f;
    begin(8, 32, 8, 64, "A Farewell to Wings", "Brimstone Row: handy for the shops, some fire damage. Something up there likes shiny things.");
    use(X_BURNT, X_COBBLES, X_SKY), room(4, 24, 76, 42, 8, 32);
    solid(4, 24, 76, 27, 8, 9, X_FLAGS), solid(4, 39, 76, 42, 8, 9, X_FLAGS);
    /* the houses stand back from it on both sides */
    room(4, 14, 76, 24, 8, 32), room(4, 42, 76, 52, 8, 32);
    house(4, 14, 18, 24, 14, 23), house(20, 14, 34, 24, 10, 23), house(38, 14, 52, 24, 18, 23), house(56, 14, 76, 24, 12, 23);
    house(4, 42, 16, 52, 10, 42), house(20, 42, 34, 52, 16, 42), house(38, 42, 50, 52, 12, 42), house(54, 42, 76, 52, 14, 42);
    for (int x = 12; x < 76; x += 14) torch(x, 26.5f, 9), torch(x + 6, 39.6f, 9);
    scratcher(18, 31, 8, 26), thing(T_SOUL, 19.5f, 32.5f, 27, 0, 0);
    solid(30, 30, 34, 33, 8, 10, X_CRATE), solid(44, 34, 46, 36, 8, 12, X_CRATE), solid(46, 34, 48, 36, 8, 10, X_CRATE), solid(60, 29, 64, 31, 8, 10, X_CRATE);
    use(X_ROCK, X_LAVA, X_SKY), room(50, 27, 54, 39, 6, 8), solid(50, 31, 54, 35, 7, 8, X_PLANKS), lamp(52, 29, 9, 11, FIRE, 1.9f), lamp(52, 37, 9, 11, FIRE, 1.9f);
    thing(T_POSTMAN, 28, 25.5f, 9, 192, 0), thing(T_POSTMAN, 40, 40.5f, 9, 192, 0), thing(T_POSTMAN, 58, 33, 8, 192, 0), thing(T_HOUND, 36, 32, 8, 192, 0), thing(T_HOUND, 48, 30, 8, 192, 0), thing(T_PIGEON, 26, 34, 18, 192, 0), thing(T_PIGEON, 42, 30, 20, 192, 0), thing(T_PIGEON, 56, 36, 18, 192, 0), thing(T_CUCUMBER, 66, 30, 8, 192, 0), thing(T_CUCUMBER, 68, 36, 8, 192, 0), thing(T_CUCUMBER, 70, 33, 8, 192, 0), hard(1), thing(T_VACUUM, 72, 33, 8, 192, 0), thing(T_GROOMER, 64, 40, 9, 192, 0), hard(2);
    thing(T_BONEBOX, 10, 25.5f, 9, 0, 0), thing(T_CELL, 10, 40.5f, 9, 0, 0), thing(T_SARDINE, 32, 31.5f, 10, 0, 0), thing(T_HAIRBOX, 45, 35, 12, 0, 0), thing(T_BARREL, 38, 26, 9, 0, 0), thing(T_BARREL, 57, 28, 8, 0, 0), thing(T_BARREL, 56, 38, 8, 0, 0), thing(T_CELLBOX, 74, 28, 8, 0, 0), thing(T_SARDINE, 74, 38, 8, 0, 0);
    /* number nine: its door is on the street, its stairs go to the roofs */
    use(X_PAPER, X_CARPET, X_BEAMS), room(21, 15, 33, 23, 9, 15), redo(20, 23, 34, 24, 8, 18, X_BURNT), redo(22, 23, 24, 24, 12, 16, X_WINDOW), redo(30, 23, 32, 24, 12, 16, X_WINDOW), door_(26, 23, 28, 24, 9, 0), bulb(27, 19, 15, 10, WARM, 1.6f), thing(T_CHAIR, 22, 16, 9, 0, 0), thing(T_CHAIR, 24, 16, 9, 0, 0), thing(T_GROOMER, 23, 20, 9, 64, 0), thing(T_MILK, 32, 22, 9, 0, 0);
    lift(30, 15, 33, 18, 9, 10), hole(30, 15, 33, 18, 15, 19), thing(T_COLLAR, 22, 22, 9, 0, 0);
    solid(20, 14, 21, 24, 18, 20, X_BURNT), solid(34, 15, 38, 17, 18, 19, X_PLANKS), solid(37, 14, 38, 24, 8, 19, X_BURNT), solid(36, 18, 38, 20, 8, 21, X_CHIMNEY);
    /* over the plank to the tall one, and in at its attic */
    use(X_PAPER, X_PLANKS, X_BEAMS), room(39, 15, 51, 23, 19, 25), redo(38, 23, 52, 24, 18, 26, X_BURNT), redo(38, 14, 39, 24, 18, 26, X_BURNT), hole(38, 15, 39, 17, 19, 23), bulb(45, 19, 25, 10, WARM, 1.6f), thing(T_KEYBIRD, 49, 21, 19, 0, 0), lamp(49, 21, 22, 5, RED_, 1.4f), thing(T_CUCUMBER, 42, 21, 19, 192, 0), thing(T_POSTMAN, 48, 17, 19, 192, 0), thing(T_HOUND, 46, 21, 19, 192, 0), thing(T_SOUL, 41, 22, 19, 0, 0), thing(T_CONE, 50, 16, 19, 0, 0);
    hole(51, 18, 52, 20, 19, 23), solid(52, 18, 56, 20, 18, 19, X_PLANKS), thing(T_NINTH, 74, 16, 21, 0, 0), thing(T_CATNIP, 60, 18, 21, 0, 0), secret(70, 14, 76, 24, 21, 26), thing(T_PIGEON, 66, 18, 24, 192, 0), solid(56, 18, 57, 20, 19, 20, X_CHIMNEY);
    /* the chapel at the end, behind the red door */
    use(X_TOMB, X_FLAGS, X_BEAMS), room(55, 43, 75, 51, 9, 20), redo(54, 42, 76, 43, 8, 23, X_BURNT), redo(56, 42, 58, 43, 12, 16, X_WINDOW), redo(72, 42, 74, 43, 12, 16, X_WINDOW), door_(64, 42, 66, 43, 9, 3), candles(57, 50, 9), candles(73, 50, 9), lamp(65, 47, 18, 12, 0x9060ff, 1.5f), row_of(T_CHAIR, 58, 46, 9, 4, 1.4f, 0), row_of(T_CHAIR, 68, 46, 9, 4, 1.4f, 0);
    trigger(TR_WAKE, 62, 44, 68, 47, 9, 14, 1, "All rise"), thing(T_GROOMER, 60, 49.5f, 9, 128, 1), thing(T_GROOMER, 70, 49.5f, 9, 128, 1), thing(T_VACUUM, 65, 50, 9, 128, 1), hard(1), thing(T_POSTMAN, 56.5f, 44, 9, 64, 1), thing(T_POSTMAN, 73.5f, 44, 9, 192, 1), thing(T_HAIR, 57, 45, 9, 0, 0), thing(T_CELL, 73, 45, 9, 0, 0);
    use(X_TOMB, X_FLAGS, X_TOMB), room(63, 53, 67, 58, 9, 14), hole(64, 52, 66, 53, 9, 13), gate(64, 51, 66, 52, 9, 1), torch(63.6f, 56, 9), flap(65, 59, 9), gate(64, 58, 66, 59, 9, 2);
    solid(66, 15, 73, 22, 21, 22, X_STRAW), hole(68, 17, 71, 20, 21, 22), redo(68, 17, 71, 20, 20, 21, X_GOLD);
    trigger(TR_WAKE, 47, 19, 51, 23, 19, 23, 2, "It has seen something shiny. It is you."), thing(T_MAGPIE, 62, 33, 20, 192, 2);
}
static void doghouse(void)
{
    clear();
    P.fog = 80, P.fogc = 0x280c08, P.tune = 9, P.par = 150, P.sky = 2, ambient[0] = .10f, ambient[1] = .05f, ambient[2] = .06f, sunc[0] = .45f, sunc[1] = .2f, sunc[2] = .18f, skyc[0] = .7f, skyc[1] = .24f, skyc[2] = .18f;
    begin(40, 6, 12, 0, "Bite-Paw and the No Dog", "Three heads. One bowl. No manners.");
    use(X_TOMB, X_CARPET, X_ROCK), hall(32, 4, 48, 16, 12, 22, 3), thing(T_COLUMN, 34, 10, 12, 0, 0), lamp(34, 10, 16, 9, FIRE, 1.6f), thing(T_COLUMN, 46, 10, 12, 0, 0), lamp(46, 10, 16, 9, FIRE, 1.6f);
    thing(T_CELLBOX, 36, 13, 12, 0, 0), thing(T_HAIRBOX, 38, 14, 12, 0, 0), thing(T_BONEBOX, 42, 14, 12, 0, 0), thing(T_SOUL, 44, 13, 12, 0, 0), thing(T_CONE, 36, 6, 12, 0, 0), thing(T_NINTH, 44, 6, 12, 0, 0);
    use(X_ROCK, X_LAVA, X_SKY), hall(8, 17, 72, 76, 8, 32, 8), door_(39, 16, 41, 17, 12, 0);
    /* the ground: a cross, a ring and a middle, with the fire between */
    solid(16, 24, 64, 68, 8, 12, X_ROCK), solid(34, 17, 46, 24, 8, 12, X_ROCK);
    use(X_ROCK, X_LAVA, X_SKY), room(24, 32, 33, 41, 9, 12), room(47, 32, 56, 41, 9, 12), room(24, 51, 33, 60, 9, 12), room(47, 51, 56, 60, 9, 12);
    solid(27, 35, 30, 38, 9, 12, X_BONES), solid(50, 35, 53, 38, 9, 12, X_BONES), solid(27, 54, 30, 57, 9, 12, X_BONES), solid(50, 54, 53, 57, 9, 12, X_BONES);
    for (int k = 0; k < 4; k++) lamp(28.5f + k % 2 * 23, 36.5f + k / 2 * 19, 14, 14, FIRE, 1.8f), pillar(19 + k % 2 * 39, 27 + k / 2 * 35, 12, 24, X_SKULLS), thing(T_COLUMN, 36.5f + k % 2 * 7, 42.5f + k / 2 * 7, 12, 0, 0), lamp(36.5f + k % 2 * 7, 42.5f + k / 2 * 7, 16, 8, FIRE, 1.2f);
    lamp(12, 40, 10, 14, FIRE, 1.6f), lamp(68, 40, 10, 14, FIRE, 1.6f), lamp(12, 60, 10, 14, FIRE, 1.6f), lamp(68, 60, 10, 14, FIRE, 1.6f);
    scratcher(19, 41, 12, 24), thing(T_CATNIP, 20.5f, 42.5f, 25, 0, 0), scratcher(58, 41, 12, 24), thing(T_NINTH, 59.5f, 42.5f, 25, 0, 0);
    /* his house */
    solid(30, 64, 50, 76, 12, 24, X_KENNEL), solid(32, 64, 48, 76, 24, 26, X_SLATES), solid(35, 64, 45, 76, 26, 28, X_SLATES), hole(35, 64, 45, 73, 12, 22), solid(35, 64, 45, 76, 8, 12, X_STRAW), lamp(40, 70, 18, 11, RED_, 1.8f), thing(T_BOWL, 33, 62.5f, 12, 0, 0), thing(T_BONEPILE, 47, 62.5f, 12, 0, 0);
    trigger(TR_WAKE, 30, 28, 50, 34, 12, 18, 1, "Oh. Good boy. Good boys."), thing(T_CERBERUS, 40, 67, 12, 128, 1);
    thing(T_HOUND, 20, 50, 12, 64, 1), hard(1), thing(T_HOUND, 60, 50, 12, 192, 1), hard(1), thing(T_PIGEON, 26, 46, 20, 64, 1), hard(2), thing(T_PIGEON, 54, 46, 20, 192, 1), hard(2);
    thing(T_SARDINE, 28.5f, 36.5f, 12, 0, 0), thing(T_CELLBOX, 51.5f, 36.5f, 12, 0, 0), thing(T_HAIRBOX, 28.5f, 55.5f, 12, 0, 0), thing(T_CATNIP, 51.5f, 55.5f, 12, 0, 0), thing(T_SARDINE, 18, 46, 12, 0, 0), thing(T_SARDINE, 62, 46, 12, 0, 0), thing(T_BONEBOX, 40, 46, 12, 0, 0), thing(T_SOUL, 22, 64, 12, 0, 0), thing(T_SOUL, 58, 64, 12, 0, 0), thing(T_CELLBOX, 18, 36, 12, 0, 0), thing(T_HAIR, 62, 36, 12, 0, 0), thing(T_SARDINE, 40, 26, 12, 0, 0);
    /* at the back of it: the ordinary cat flap */
    hole(39, 73, 41, 75, 12, 16), gate(39, 73, 41, 74, 12, 1), still(39, 74.85f, 41, 75, 12, 16, X_FLAP), lamp(40, 74, 14, 5, 0x50ff90, 1.8f), finish(39, 74, 41, 75, 12, 16);
}
static void nine_lives(void)                    /* wave after wave, for as long as he lasts */
{
    clear();
    P.fog = 60, P.fogc = 0x181020, P.tune = 4, P.arena = 5, P.sky = 1, ambient[0] = .10f, ambient[1] = .08f, ambient[2] = .13f, sunc[0] = .3f, sunc[1] = .3f, sunc[2] = .6f, skyc[0] = .3f, skyc[1] = .3f, skyc[2] = .6f;
    begin(40, 32, 8, 0, "Moving Pit-ures", "No way out. No way in, either, but nobody has told them.");
    use(X_SKULLS, X_COBBLES, X_SKY), hall(16, 16, 64, 64, 8, 30, 8);
    solid(16, 16, 64, 20, 8, 13, X_TOMB), solid(16, 60, 64, 64, 8, 13, X_TOMB), steps(38, 20, 42, 25, 8, 's', X_TOMB), steps(38, 55, 42, 60, 8, 'n', X_TOMB);
    use(X_ROCK, X_LAVA, X_SKY), room(18, 36, 22, 44, 6, 8), room(58, 36, 62, 44, 6, 8), lamp(20, 40, 10, 12, FIRE, 1.7f), lamp(60, 40, 10, 12, FIRE, 1.7f);
    for (int k = 0; k < 4; k++) pillar(27 + k % 2 * 23, 27 + k / 2 * 23, 8, 18, X_BONES), thing(T_COLUMN, 33 + k % 2 * 14, 33 + k / 2 * 14, 8, 0, 0), lamp(33 + k % 2 * 14, 33 + k / 2 * 14, 12, 10, k == 1 || k == 2 ? 0x9060ff : FIRE, 1.6f), torch(24 + k % 2 * 32, 18 + k / 2 * 44, 13);
    scratcher(39, 39, 8, 24), thing(T_NINTH, 40.5f, 40.5f, 25, 0, 0);
    static const uint8_t who[5][8] = { { T_MOUSE, T_MOUSE, T_MOUSE, T_MOUSE, T_HOUND, T_HOUND, T_MOUSE, T_MOUSE }, { T_POSTMAN, T_POSTMAN, T_CUCUMBER, T_CUCUMBER, T_PIGEON, T_PIGEON, T_POSTMAN, T_CUCUMBER }, { T_VACUUM, T_VACUUM, T_HOUND, T_HOUND, T_POSTMAN, T_POSTMAN, T_HOUND, T_HOUND },
        { T_GROOMER, T_GROOMER, T_PIGEON, T_PIGEON, T_VACUUM, T_CUCUMBER, T_CUCUMBER, T_PIGEON }, { T_MAGPIE, T_GROOMER, T_HOUND, T_HOUND, T_VACUUM, T_MOUSE, T_MOUSE, T_MOUSE } };
    static const uint8_t at[8][2] = { { 40, 53 }, { 40, 27 }, { 25, 40 }, { 55, 40 }, { 30, 53 }, { 50, 53 }, { 30, 26 }, { 50, 26 } };
    for (int w = 0; w < 5; w++) for (int k = 0; k < 8; k++) thing(who[w][k], at[k][0], at[k][1], 8, 0, w + 1), k > 5 ? hard(1) : (void)0;
    thing(T_NAILGUN, 40, 46, 8, 0, 0), thing(T_BLUNDER, 40, 18, 13, 0, 0), thing(T_HAIRGUN, 40, 62, 13, 0, 0), thing(T_LASER, 28.5f, 40, 8, 0, 0), thing(T_TAILS, 51.5f, 40, 8, 0, 0);
    for (int k = 0; k < 4; k++) thing(T_SARDINE, 24 + k % 2 * 32, 30 + k / 2 * 20, 8, 0, 0), thing(T_BONEBOX, 30 + k % 2 * 20, 18 + k / 2 * 44, 13, 0, 0), thing(k & 1 ? T_CELLBOX : T_HAIRBOX, 24 + k % 2 * 32, 34 + k / 2 * 12, 8, 0, 0);
    thing(T_CONE, 40, 36, 8, 0, 0), thing(T_CATNIP, 20, 34, 8, 0, 0), thing(T_SOUL, 60, 34, 8, 0, 0);
}
static void old_house(void)                     /* the one he remembers, at the size it was. Nothing in it means any harm, bar one */
{
    clear();
    P.fog = 90, P.fogc = 0x0c1020, P.tune = 10, P.par = 0, ambient[0] = .07f, ambient[1] = .08f, ambient[2] = .13f;
    begin(14, 37, 4, 128, "Tom Stand Still", "The old house. It is three o'clock in the morning, and it always will be.");
    use(X_PAPER, X_CARPET, X_WHITEWASH), room(8, 8, 44, 40, 4, 27);
    /* the window, and the moon in it */
    solid(18, 40, 28, 41, 12, 23, X_SKY), solid(22, 40, 24, 41, 12, 23, X_WHITEWASH), solid(18, 40, 28, 41, 17, 18, X_WHITEWASH), lamp(21, 37, 17, 20, COLD, 1.9f), lamp(25, 30, 15, 16, COLD, .7f);
    /* the sofa: far too big, as it ought to be */
    solid(9, 14, 12, 34, 4, 15, X_SOFA), solid(12, 14, 18, 34, 4, 9, X_SOFA), solid(12, 14, 18, 17, 9, 12, X_SOFA), solid(12, 31, 18, 34, 9, 12, X_SOFA), solid(18, 22, 20, 26, 4, 6, X_SOFA), solid(18, 23, 19, 25, 6, 8, X_SOFA);
    /* a table to go under */
    solid(24, 19, 34, 29, 11, 12, X_PLANKS), post(24, 19, 4, 11, X_BEAMS), post(32, 19, 4, 11, X_BEAMS), post(24, 27, 4, 11, X_BEAMS), post(32, 27, 4, 11, X_BEAMS), solid(28, 23, 30, 25, 12, 14, X_MARBLE), thing(T_SARDINE, 29, 21, 12, 0, 0);
    /* the fire has been left in */
    solid(20, 8, 32, 11, 4, 27, X_BRICK), hole(23, 9, 29, 11, 5, 11), redo(24, 9, 28, 10, 4, 5, X_LAVA), solid(19, 8, 33, 12, 13, 14, X_MARBLE), lamp(26, 11.5f, 7, 18, FIRE, 2.0f), still(25, 11, 27, 11.15f, 16, 20, X_CLOCK), candles(21, 11.5f, 14), candles(31, 11.5f, 14), thing(T_PLANT, 29, 11.5f, 14, 0, 0);
    /* the sideboard, and the record player on it */
    solid(35, 14, 44, 32, 4, 12, X_PLANKS), solid(36, 18, 43, 28, 12, 14, X_STEEL), solid(37, 20, 42, 25, 14, 15, X_VINYL), solid(39, 22, 40, 23, 14, 15, X_REDTILE), post(41, 26, 14, 16, X_STEEL), corner(37, 20, 14, 15, SH_NE, X_VINYL), corner(41, 20, 14, 15, SH_NW, X_VINYL), corner(37, 24, 14, 15, SH_SE, X_VINYL), corner(41, 24, 14, 15, SH_SW, X_VINYL);
    solid(34, 28, 35, 31, 4, 6, X_CRATE), solid(34, 29, 35, 32, 6, 8, X_CRATE), solid(33, 28, 34, 31, 4, 5, X_CRATE), lamp(39, 22, 20, 11, WARM, 1.6f), thing(T_NINTH, 39.5f, 22.5f, 15, 0, 0);
    tell(36, 18, 43, 28, 14, 18, "The record player. Still warm. Somebody has been sitting on it."), tell(35, 28, 44, 32, 12, 16, "Purrmanent Waves. Moving Pigeons. Grace Under Pillow. All the good ones."), tell(12, 17, 18, 31, 9, 13, "His spot. It has never been given to anybody else.");
    scratcher(35, 34, 4, 21), thing(T_TAILS, 36.5f, 35.5f, 22, 0, 0);
    thing(T_MOUSE, 30, 34, 4, 128, 0), thing(T_MOUSE, 22, 16, 4, 0, 0), thing(T_MOUSE, 29, 24, 4, 64, 0);
    for (int k = 0; k < 9; k++) thing(T_TREAT, 13.5f + k % 3 * 1.5f, 20 + k / 3 * 3, 9, 0, 0);
    /* the kitchen */
    use(X_BATH, X_LINO, X_WHITEWASH), room(46, 8, 74, 40, 4, 27), hole(44, 34, 46, 38, 4, 15), hole(39, 34, 44, 38, 4, 15);
    solid(66, 9, 74, 28, 4, 13, X_KENNEL), solid(65, 9, 74, 28, 13, 14, X_MARBLE), hole(68, 14, 72, 20, 12, 14), redo(68, 14, 72, 20, 11, 12, X_STEEL), solid(66, 30, 74, 38, 4, 25, X_STEEL), hole(66, 31, 67, 37, 13, 23), redo(67, 31, 68, 37, 13, 23, X_LAMP), lamp(63, 34, 16, 16, WHITE_, 1.6f);
    solid(74, 12, 75, 22, 17, 24, X_SKY), solid(74, 16, 75, 18, 17, 24, X_WHITEWASH), lamp(71, 17, 20, 15, COLD, 1.6f), solid(56, 18, 58, 22, 4, 9, X_PLANKS), solid(54, 17, 60, 23, 9, 10, X_PLANKS), solid(52, 19, 54, 21, 4, 7, X_SOFA), solid(63, 32, 66, 34, 4, 6, X_CRATE), solid(64, 32, 66, 34, 6, 9, X_CRATE), solid(61, 24, 65, 27, 4, 7, X_CRATE), solid(63, 24, 65, 26, 7, 10, X_CRATE), solid(62, 26, 63, 27, 7, 8, X_CRATE);
    thing(T_BOWL, 50, 10, 4, 0, 0), thing(T_SARDINE, 50, 10.6f, 5, 0, 0), thing(T_SARDINE, 70, 24, 14, 0, 0), thing(T_CELLBOX, 70, 11, 14, 0, 0), thing(T_CONE, 57, 20, 10, 0, 0), thing(T_HAIRBOX, 66.5f, 34.5f, 13, 0, 0), tell(47, 8, 54, 13, 4, 9, "His bowl. You can see the bottom of it. This is an emergency.");
    use(X_PLANKS, X_PLANKS, X_PLANKS), room(48, 42, 56, 50, 4, 14), hole(49, 40, 54, 42, 4, 11), lamp(52, 47, 10, 8, RED_, 1.1f), trigger(TR_WAKE, 48, 36, 56, 43, 4, 10, 1, "It lives in the cupboard. It has always lived in the cupboard."), thing(T_VACUUM, 52, 48, 4, 128, 1);
    lamp(57, 20, 23, 17, WARM, .8f);
    still(60, 39.85f, 62, 40, 4, 8, X_FLAP), lamp(61, 38.6f, 7, 8, 0x50ff90, 1.8f), finish_to(60, 39, 62, 40, 4, 8, 3), still(56, 8, 58, 8.15f, 14, 18, X_CLOCK);
}
static void (*const forge[])(void) = { coal_cellar, drains, catacombs, kennels, waiting_room, dust_works, bath_house, brimstone_row, doghouse, nine_lives, old_house };
enum { PLACES = sizeof forge / sizeof *forge };
