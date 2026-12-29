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

static void coal_cellar(void)
{
    clear();
    P.fog = 34, P.fogc = 0x0c0a12, P.tune = 1, P.par = 90;
    begin(10, 8, 8, 0, "The Coal Cellar", "Somebody left the cat flap open. It was not the usual cat flap.");
    /* where he comes in: under the coal hole, with the moon looking down it */
    use(X_WHITEWASH, X_FLAGS, X_BEAMS), room(6, 6, 16, 17, 8, 15);
    use(X_BRICK, X_FLAGS, X_BRICK), room(9, 7, 11, 9, 15, 24), solid(9, 7, 11, 9, 24, 25, X_SKY);
    skyc[0] = .5f, skyc[1] = .7f, skyc[2] = 1.3f, lamp(10, 8, 21, 9, COLD, 1.7f), lamp(10, 8, 14, 7, COLD, .8f);
    solid(6, 13, 9, 17, 8, 10, X_COAL), solid(6, 14, 8, 17, 10, 12, X_COAL), solid(6, 15, 7, 17, 12, 13, X_COAL);
    solid(14, 7, 16, 9, 8, 10, X_CRATE), solid(14, 7, 15, 8, 10, 12, X_CRATE);
    bulb(13, 13.5f, 15, 9, WARM, 1.7f);
    tell(6, 6, 16, 9, 8, 16, "WASD walks, the mouse looks about, the button scratches");
    thing(T_MOUSE, 14, 15, 8, 160, 0), thing(T_TREAT, 7, 13.5f, 10, 0, 0), thing(T_TREAT, 6.6f, 15.8f, 13, 0, 0), thing(T_MILK, 15, 11, 8, 0, 0);
    /* the passage, and the boiler room */
    use(X_BRICK, X_FLAGS, X_BRICK), room(17, 11, 26, 14, 8, 13), door_(16, 11, 17, 13, 8, 0);
    lamp(21, 12.5f, 12, 7, WARM, 1.2f), thing(T_LAMP, 21, 12.5f, 13, 0, 0);
    thing(T_MOUSE, 23, 12, 8, 192, 0), thing(T_MOUSE, 25, 13, 8, 192, 0);
    use(X_BURNT, X_FLAGS, X_PIPES), hall(26, 6, 44, 24, 8, 18, 3);
    pillar(33, 13, 8, 18, X_STEEL);
    use(X_STEEL, X_GRATE, X_STEEL), solid(33, 6, 37, 8, 8, 14, X_STEEL), solid(34, 7, 36, 8, 9, 11, X_LAVA), lamp(35, 9, 10, 11, FIRE, 2.2f);
    bulb(30, 19, 18, 10, WARM, 1.2f), bulb(40, 19, 18, 10, WARM, 1.2f), lamp(35, 14.5f, 16, 9, RED_, .9f);
    thing(T_NAILGUN, 35, 11, 8, 0, 0), row_of(T_BONES, 30, 9, 8, 3, 1, 0);
    thing(T_HOUND, 41, 20, 8, 200, 0), thing(T_HOUND, 29, 21, 8, 130, 0), thing(T_MOUSE, 41, 10, 8, 200, 0), thing(T_MOUSE, 42, 13, 8, 200, 0), hard(2);
    thing(T_BARREL, 42.5f, 16, 8, 0, 0), thing(T_BARREL, 42.5f, 17.2f, 8, 0, 0), thing(T_SARDINE, 27.2f, 14, 8, 0, 0);
    /* up the steps to the store, where the blue tag is */
    use(X_BRICK, X_PLANKS, X_BEAMS), room(44, 14, 52, 18, 8, 19), steps(45, 14, 51, 18, 8, 'e', X_FLAGS), solid(51, 14, 52, 18, 8, 14, X_FLAGS);
    room(52, 8, 68, 24, 14, 22), lamp(48, 16, 17, 7, WARM, .9f), thing(T_TORCH, 51.4f, 14.4f, 14, 0, 0);
    bulb(57, 12, 22, 10, WARM, 1.5f), bulb(63, 20, 22, 10, WARM, 1.5f);
    solid(56, 15, 58, 19, 14, 18, X_CRATE), solid(58, 17, 59, 19, 14, 16, X_CRATE), solid(62, 10, 65, 12, 14, 18, X_CRATE), solid(62, 12, 63, 13, 14, 16, X_CRATE);
    thing(T_KEYFISH, 66, 10, 14, 0, 0), lamp(66, 10, 17, 5, 0x40a0ff, 1.3f);
    thing(T_POSTMAN, 65, 15, 14, 190, 0), thing(T_POSTMAN, 60, 22, 14, 160, 0), thing(T_MOUSE, 60, 11, 14, 190, 0), thing(T_MOUSE, 61, 14, 14, 190, 0), thing(T_BONEBOX, 57, 16, 18, 0, 0), thing(T_COLLAR, 64, 11, 18, 0, 0);
    thing(T_BOX, 54, 22, 14, 0, 0), thing(T_MILK, 67, 22, 14, 0, 0);
    /* a wall that isn't, behind the crates: he fits */
    use(X_PAPER, X_CARPET, X_BEAMS), room(56, 25, 62, 31, 14, 19), hole(58, 24, 60, 25, 14, 18), hidden(58, 24, 60, 25, 14, 18, X_BRICK);
    secret(56, 25, 62, 31, 14, 19), candles(57, 30, 14), candles(61, 30, 14), thing(T_NINTH, 59, 29, 14, 0, 0);
    /* back across the boilers, the blue door, and the long gallery over the drain */
    use(X_BRICK, X_COBBLES, X_BRICK), room(33, 25, 37, 34, 8, 14), door_(34, 24, 36, 25, 8, 1), torch(33.4f, 29, 8), torch(36.6f, 29, 8);
    use(X_TOMB, X_COBBLES, X_ROCK), hall(24, 34, 48, 52, 8, 20, 4);
    use(X_SEWER, X_SLIME, X_ROCK), solid(30, 38, 42, 48, 7, 8, -1), solid(30, 38, 42, 48, 4, 7, -1);
    for (int y = 4; y < 8; y++) for (int i = 0; i < 12; i++) { dress(30 + i, y, 37, X_SEWER), dress(30 + i, y, 48, X_SEWER); if (i < 10) dress(29, y, 38 + i, X_SEWER), dress(42, y, 38 + i, X_SEWER); }
    solid(30, 38, 42, 48, 3, 5, X_SLIME), lamp(36, 43, 6.5f, 10, SICK, 1.3f);
    solid(35, 38, 37, 48, 7, 8, X_PLANKS), pillar(34, 42, 5, 8, X_TOMB), solid(35, 42, 37, 45, 7, 8, X_PLANKS);
    steps(40, 38, 42, 41, 5, 's', X_SEWER);
    torch(25, 40, 8), torch(47, 40, 8), torch(25, 46, 8), torch(47, 46, 8);
    thing(T_HOUND, 27, 48, 8, 128, 0), thing(T_HOUND, 45, 48, 8, 128, 0), thing(T_POSTMAN, 36, 50.5f, 8, 128, 0), thing(T_MOUSE, 32, 50, 8, 128, 0), thing(T_MOUSE, 40, 50, 8, 128, 0), thing(T_POSTMAN, 26, 43, 8, 64, 0), hard(2);
    thing(T_BARREL, 29, 50, 8, 0, 0), thing(T_BARREL, 43, 50, 8, 0, 0), row_of(T_BONES, 36, 39, 8, 4, 0, 2), thing(T_SARDINE, 31, 45, 5, 0, 0);
    /* the flap */
    use(X_TOMB, X_FLAGS, X_TOMB), room(34, 52, 38, 58, 8, 14), candles(34.6f, 57, 8), candles(37.4f, 57, 8);
    for (int x = 35; x < 37; x++) for (int y = 8; y < 12; y++) dress(x, y, 58, X_FLAP);
    lamp(36, 57, 10, 6, 0x50ff90, 1.5f), finish(35, 56, 37, 58, 8, 14);
}
static void (*const forge[])(void) = { coal_cellar };
enum { PLACES = sizeof forge / sizeof *forge };
