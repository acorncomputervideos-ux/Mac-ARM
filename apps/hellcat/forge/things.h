/* The forge, sixth part (original): what lies about, what flies about, and what he carries. */
static void spin(int f) { turn('y', f * 45, 0, 0, 0); }
static void fishbone(float y, float z, float len, int ramp)     /* lying along z */
{
    K(ramp, 0, y, z, 0, y, z + len, .014f, .012f, 0), E(ramp, 0, y, z + len + .03f, .035f, .05f, .06f, .01f);
    for (int s = -1; s <= 1; s += 2) { E(R_RUBBER, s * .033f, y + .012f, z + len + .04f, .01f, .013f, .013f, 0), K(ramp, 0, y, z, 0, y + s * .06f, z - .06f, .012f, .010f, 0); }
    for (int i = 0; i < 4; i++) for (int s = -1; s <= 1; s += 2) K(ramp, 0, y, z + len * (.2f + i * .2f), 0, y + s * (.035f + i * .012f), z + len * (.1f + i * .2f), .009f, .006f, 0);
}
static void bowl(int r, int in) { K(r, 0, .02f, 0, 0, .12f, 0, .20f, .24f, 0), E(in, 0, .30f, 0, .24f, .07f, .24f, 0); }
static void tag(int r) { E(r, 0, .42f, 0, .15f, .17f, .035f, 0), E(R_STEEL, 0, .60f, 0, .05f, .05f, .02f, 0); }
static void thing_(int k, int f)
{
    float w = sinf(f * 1.5708f), v = cosf(f * 1.5708f);
    switch (k) {
    case T_MILK: K(R_GLASS, 0, .10f, 0, 0, .34f, 0, .12f, .12f, 0), K(R_WHITE, 0, .10f, 0, 0, .30f, 0, .123f, .123f, 0), K(R_GLASS, 0, .34f, 0, 0, .52f, 0, .11f, .05f, .03f), E(R_RED, 0, .56f, 0, .065f, .03f, .065f, 0); break;
    case T_SARDINE: B(R_GOLD, 0, .07f, 0, .28f, .07f, .19f, .05f, 0), B(R_STEEL, 0, .13f, 0, .24f, .02f, .15f, .01f, 0); for (int i = -1; i <= 1; i++) E(R_PIGEON, i * .0f, .16f, i * .09f, .20f, .045f, .045f, 0), E(R_STEEL, .16f, .165f, i * .09f, .05f, .04f, .042f, 0); K(R_STEEL, -.26f, .14f, 0, -.32f, .34f, 0, .05f, .07f, 0); break;
    case T_TREAT: spin(f); E(R_BISCUIT, 0, .20f, 0, .11f, .07f, .04f, 0), K(R_BISCUIT, -.08f, .20f, 0, -.17f, .27f, 0, .03f, .035f, .02f), K(R_BISCUIT, -.08f, .20f, 0, -.17f, .13f, 0, .03f, .035f, .02f), E(R_RUBBER, .06f, .22f, .035f, .014f, .014f, .012f, 0); break;
    case T_COLLAR: for (int i = 0; i < 16; i++) { float t = i * .3927f; K(R_RED, cosf(t) * .22f, .16f, sinf(t) * .22f, cosf(t + .4f) * .22f, .16f, sinf(t + .4f) * .22f, .045f, .045f, 0); if (i & 1) K(R_STEEL, cosf(t) * .24f, .16f, sinf(t) * .24f, cosf(t) * .33f, .17f, sinf(t) * .33f, .03f, .003f, 0); } E(R_GOLD, 0, .07f, .25f, .06f, .07f, .02f, 0); break;
    case T_CONE: for (int i = 0; i < 18; i++) { float t = i * .349f; K(R_GLASS, cosf(t) * .16f, .06f, sinf(t) * .16f, cosf(t) * .36f, .48f, sinf(t) * .36f, .035f, .06f, .02f); } for (int i = 0; i < 12; i++) { float t = i * .5236f; K(R_BLUE, cosf(t) * .16f, .06f, sinf(t) * .16f, cosf(t + .53f) * .16f, .06f, sinf(t + .53f) * .16f, .03f, .03f, 0); } break;
    case T_BONES: for (int i = 0; i < 3; i++) push(), turn('y', 60 * i + 20, 0, 0, 0), fishbone(.06f + i * .03f, -.13f, .24f, R_BONE), pop(); break;
    case T_BONEBOX: B(R_WOOD, 0, .14f, 0, .27f, .14f, .20f, .02f, 0), B(R_IRON, 0, .14f, 0, .275f, .025f, .205f, .01f, 0); for (int i = 0; i < 5; i++) push(), turn('x', -70 + i * 14, 0, .26f, 0), move(-.18f + i * .09f, .20f, -.04f), fishbone(.06f, 0, .22f, R_BONE), pop(); break;
    case T_HAIR: E(R_WOOD, 0, .13f, 0, .16f, .12f, .15f, 0); for (int i = 0; i < 14; i++) { float t = i * 2.4f, u = i * .11f; K(R_CARD, cosf(t) * .14f, .10f + u * .09f, sinf(t) * .14f, cosf(t + .7f) * .19f, .14f + u * .09f, sinf(t + .7f) * .19f, .016f, .005f, .01f); } break;
    case T_HAIRBOX: B(R_CARD, 0, .16f, 0, .26f, .16f, .22f, .015f, 0); for (int i = -1; i <= 1; i++) E(R_WOOD, i * .15f, .36f, (i & 1) * .05f, .13f, .11f, .12f, 0); B(R_RED, 0, .16f, .21f, .12f, .06f, .02f, .005f, 0); break;
    case T_CELL: K(R_RUBBER, 0, .08f, 0, 0, .28f, 0, .08f, .08f, 0), K(R_GOLD, 0, .28f, 0, 0, .36f, 0, .082f, .082f, 0), E(R_STEEL, 0, .46f, 0, .03f, .03f, .03f, 0), B(R_REDGLOW, 0, .20f, .075f, .02f, .05f, .012f, .005f, 0); break;
    case T_CELLBOX: B(R_IRON, 0, .15f, 0, .24f, .15f, .16f, .03f, 0); for (int i = -1; i <= 1; i++) K(R_GOLD, i * .14f, .26f, 0, i * .14f, .40f, 0, .055f, .055f, 0), E(R_REDGLOW, i * .14f, .46f, 0, .03f, .03f, .03f, 0); B(R_REDGLOW, 0, .14f, .16f, .14f, .03f, .01f, .005f, 0); break;
    case T_SOUL: E(R_PURPLE, 0, .45f, 0, .15f, .17f, .15f, 0), E(R_BLUE, 0, .43f, 0, .155f, .10f, .155f, .05f); for (int s = -1; s <= 1; s += 2) K(R_PURPLE, s * .08f, .56f, 0, s * .12f, .70f, 0, .05f, .005f, 0), E(R_FLAME, s * .06f, .47f, .135f, .03f, .035f, .03f, 0); K(R_BLUE, 0, .34f, 0, w * .10f, .16f, 0, .09f, .01f, .06f); break;
    case T_NAILGUN: spin(f); move(0, .10f, -.2f), B(R_STEEL, 0, .24f, .12f, .06f, .08f, .22f, .03f, 0), B(R_GOLD, 0, .10f, -.02f, .045f, .11f, .05f, .02f, 0), K(R_IRON, 0, .24f, .3f, 0, .24f, .48f, .035f, .03f, 0), fishbone(.38f, -.05f, .32f, R_BONE); break;
    case T_BLUNDER: spin(f); move(0, .10f, -.3f), K(R_WOOD, 0, .10f, -.08f, 0, .22f, .16f, .06f, .05f, 0), K(R_STEEL, 0, .24f, .12f, 0, .24f, .50f, .06f, .07f, 0), K(R_STEEL, 0, .24f, .50f, 0, .24f, .66f, .08f, .15f, .02f), E(R_RUBBER, 0, .24f, .78f, .12f, .12f, .04f, 0), K(R_RED, 0, .24f, .24f, 0, .24f, .40f, .075f, .075f, 0); break;
    case T_HAIRGUN: spin(f); move(0, .12f, -.3f), K(R_TEAL, 0, .24f, .0f, 0, .24f, .52f, .11f, .11f, 0), K(R_GOLD, 0, .24f, .52f, 0, .24f, .56f, .13f, .13f, 0), E(R_WOOD, 0, .24f, .66f, .10f, .10f, .08f, 0), E(R_PINK, 0, .40f, .06f, .10f, .09f, .12f, .02f), B(R_WOOD, 0, .06f, .08f, .035f, .11f, .05f, .02f, 0); break;
    case T_LASER: spin(f); K(R_STEEL, 0, .28f, -.16f, 0, .28f, .16f, .05f, .05f, 0), K(R_GOLD, 0, .28f, .12f, 0, .28f, .20f, .055f, .045f, 0), E(R_REDGLOW, 0, .28f, .26f, .035f, .035f, .03f, 0), B(R_RED, 0, .335f, -.02f, .02f, .015f, .04f, .008f, 0), K(R_STEEL, -.04f, .28f, -.20f, -.10f, .16f, -.24f, .01f, .01f, 0); break;
    case T_TAILS: E(R_GOLD, 0, .22f, 0, .09f, .08f, .09f, 0); for (int i = -4; i <= 4; i++) { float t = i * .32f; K(R_CAT, 0, .24f, 0, sinf(t) * .24f, .24f + cosf(t) * .24f, 0, .035f, .04f, 0), K(R_CAT, sinf(t) * .24f, .24f + cosf(t) * .24f, 0, sinf(t + .25f + w * .1f) * .42f, .24f + cosf(t + .25f) * .42f, 0, .04f, .03f, 0), E(i & 1 ? R_BLUE : R_PURPLE, sinf(t + .25f + w * .1f) * .44f, .24f + cosf(t + .25f) * .44f, 0, .035f, .04f, .035f, 0); } break;
    case T_KEYFISH: spin(f); tag(R_BLUE), E(R_WHITE, -.02f, .42f, .03f, .08f, .045f, .02f, 0), K(R_WHITE, .05f, .42f, .03f, .11f, .42f, .03f, .015f, .045f, 0), E(R_WHITE, -.02f, .42f, -.03f, .08f, .045f, .02f, 0); break;
    case T_KEYMOUSE: spin(f); tag(R_EYE), E(R_IRON, .01f, .40f, .03f, .085f, .05f, .02f, 0), E(R_IRON, -.06f, .46f, .03f, .03f, .03f, .02f, 0), E(R_IRON, .01f, .40f, -.03f, .085f, .05f, .02f, 0); break;
    case T_KEYBIRD: spin(f); tag(R_REDGLOW), E(R_WHITE, 0, .40f, .03f, .06f, .045f, .02f, 0), E(R_WHITE, -.05f, .47f, .03f, .035f, .03f, .02f, 0), K(R_WHITE, .04f, .42f, .03f, .10f, .48f, .03f, .025f, .01f, 0), E(R_WHITE, 0, .40f, -.03f, .06f, .045f, .02f, 0); break;
    case T_CATNIP: spin(f); K(R_WOOD, 0, .08f, 0, 0, .20f, 0, .03f, .03f, 0); for (int i = 0; i < 9; i++) { float t = i * 2.4f; K(R_LEAF, 0, .16f + i * .03f, 0, cosf(t) * .16f, .26f + i * .035f, sinf(t) * .16f, .03f, .05f, 0); } E(R_GOO, 0, .56f, 0, .06f, .08f, .06f, 0), B(R_RED, 0, .20f, 0, .07f, .025f, .07f, .01f, 0); break;
    case T_NINTH: for (int i = 0; i < 12; i++) { float t = i * .5236f; K(R_FLAME, cosf(t) * .20f, .80f, sinf(t) * .20f, cosf(t + .53f) * .20f, .80f, sinf(t + .53f) * .20f, .02f, .02f, 0); } spin(f); E(R_CAT, 0, .46f, 0, .19f, .17f, .16f, 0), E(R_GOLD, 0, .44f, .02f, .195f, .08f, .165f, 0); for (int s = -1; s <= 1; s += 2) K(R_CAT, s * .11f, .57f, 0, s * .16f, .72f, 0, .06f, .008f, .02f), E(R_GOO, s * .07f, .49f, .14f, .04f, .04f, .03f, 0); break;
    case T_BOX: B(R_CARD, 0, .30f, 0, .42f, .30f, .36f, .01f, 0), B(R_RUBBER, 0, .58f, 0, .39f, .03f, .33f, .005f, 0); push(), turn('z', 30, -.42f, .6f, 0), B(R_CARD, -.56f, .60f, 0, .14f, .012f, .34f, .005f, 0), pop(), push(), turn('z', -30, .42f, .6f, 0), B(R_CARD, .56f, .60f, 0, .14f, .012f, .34f, .005f, 0), pop(); B(R_RED, 0, .30f, .355f, .10f, .07f, .01f, .003f, 0); break;
    case T_BARREL: K(R_RED, 0, .20f, 0, 0, .82f, 0, .30f, .30f, 0); for (int i = 0; i < 3; i++) K(R_IRON, 0, .14f + i * .37f, 0, 0, .18f + i * .37f, 0, .315f, .315f, 0); B(R_EYE, 0, .52f, .29f, .13f, .13f, .02f, .01f, 0), E(R_RUBBER, 0, .54f, .315f, .05f, .06f, .015f, 0), E(R_FLAME, .08f, 1.13f, 0, .02f, .02f, .02f, 0); break;
    case T_LAMP: K(R_IRON, 0, 0, 0, 0, -.30f, 0, .012f, .012f, 0), K(R_TEAL, 0, -.32f, 0, 0, -.44f, 0, .06f, .22f, 0), E(R_FLAME, 0, -.62f, 0, .10f, .10f, .10f, 0); break;
    case T_TORCH: K(R_IRON, 0, 0, 0, 0, 1.40f, 0, .035f, .05f, 0), K(R_IRON, 0, 1.40f, 0, 0, 1.52f, 0, .06f, .14f, 0), E(R_IRON, 0, .02f, 0, .16f, .04f, .16f, 0), E(R_EMBER, w * .02f, 1.70f, 0, .12f, .20f, .12f, 0), K(R_EMBER, w * .03f, 1.75f, 0, v * .08f, 2.05f + w * .06f, 0, .10f, .01f, .05f), E(R_FLAME, 0, 1.66f, .05f, .07f, .13f, .09f, 0); break;
    case T_CANDLES: for (int i = -1; i <= 1; i++) { float h = i ? .20f + (i > 0) * .1f : .42f; K(R_WHITE, i * .14f, 0, 0, i * .14f, h, 0, .05f, .045f, 0), E(R_FLAME, i * .14f + w * .008f, h + .11f, 0, .028f, .06f + v * i * .012f, .028f, 0); } E(R_WHITE, 0, .01f, 0, .24f, .035f, .14f, .02f); break;
    case T_SPIKES: for (int i = 0; i < 9; i++) K(R_STEEL, (i % 3 - 1) * .28f, 0, (i / 3 - 1) * .28f, (i % 3 - 1) * .28f, .60f, (i / 3 - 1) * .28f, .06f, .004f, 0); break;
    case T_BONEPILE: for (int i = 0; i < 14; i++) { float t = i * 2.4f, r = .28f - i * .015f; K(R_BONE, cosf(t) * r, .04f + i * .018f, sinf(t) * r, cosf(t + 2) * r, .06f + i * .02f, sinf(t + 2) * r, .03f, .035f, 0); } E(R_BONE, 0, .40f, .05f, .14f, .13f, .13f, 0); for (int s = -1; s <= 1; s += 2) E(R_RUBBER, s * .05f, .42f, .16f, .035f, .04f, .03f, 0), K(R_BONE, s * .08f, .48f, .03f, s * .11f, .60f, .02f, .045f, .01f, .01f); break;
    case T_BOWL: bowl(R_RED, R_WOOD), B(R_WHITE, 0, .09f, .22f, .10f, .03f, .02f, .005f, 0); break;
    case T_PLANT: K(R_WOOD, 0, .05f, 0, 0, .30f, 0, .16f, .22f, 0); for (int i = 0; i < 10; i++) { float t = i * 2.4f; K(R_LEAF, 0, .35f, 0, cosf(t) * .22f, .75f + (i % 3) * .14f, sinf(t) * .22f, .025f, .06f, 0), K(R_LEAF, cosf(t) * .22f, .75f + (i % 3) * .14f, sinf(t) * .22f, cosf(t) * .42f, .70f + (i % 3) * .1f, sinf(t) * .42f, .06f, .01f, 0); } break;
    case T_CHAIR: B(R_RED, 0, .45f, 0, .26f, .05f, .24f, .03f, 0), B(R_RED, 0, .80f, -.22f, .26f, .28f, .04f, .03f, 0); for (int i = 0; i < 4; i++) K(R_STEEL, i & 1 ? .22f : -.22f, .42f, i & 2 ? .2f : -.2f, i & 1 ? .24f : -.24f, .02f, i & 2 ? .22f : -.22f, .02f, .02f, 0); break;
    case T_COLUMN: K(R_BONE, 0, .22f, 0, 0, 1.20f, 0, .20f, .17f, 0), B(R_BONE, 0, .10f, 0, .28f, .10f, .28f, .02f, 0), B(R_BONE, 0, 1.40f, 0, .26f, .08f, .26f, .02f, 0), E(R_EMBER, w * .02f, 1.62f, 0, .16f, .16f + v * .02f, .16f, 0), E(R_FLAME, 0, 1.60f, .08f, .09f, .10f, .10f, 0); break;
    case T_CAGE: for (int i = 0; i < 12; i++) { float t = i * .5236f; K(R_IRON, cosf(t) * .36f, .1f, sinf(t) * .36f, cosf(t) * .36f, 1.0f, sinf(t) * .36f, .018f, .018f, 0), K(R_IRON, cosf(t) * .36f, 1.0f, sinf(t) * .36f, 0, 1.35f, 0, .018f, .018f, 0); } E(R_IRON, 0, .06f, 0, .40f, .05f, .40f, 0), K(R_IRON, 0, 1.3f, 0, 0, 3.0f, 0, .02f, .02f, 0), E(R_BONE, 0, .55f, 0, .12f, .11f, .11f, 0); break;
    }
}
static void effect(int k, int f)                /* f from 0 to 1 */
{
    float t = f / 5.f;
    if (k == FX_LETTER) push(), turn('z', f * 40, 0, 0, 0), B(R_PAPER, 0, 0, 0, .17f, .11f, .012f, .004f, 0), E(R_RED, 0, 0, .012f, .035f, .035f, .01f, 0), pop(), K(R_EMBER, 0, .02f, -.02f, f * .1f - .05f, .26f, -.02f, .12f, .01f, 0), K(R_FLAME, .08f, .02f, -.03f, .12f, .20f, -.03f, .06f, .01f, 0);
    if (k == FX_BONE) push(), turn('z', f * 90, 0, 0, 0), fishbone(0, -.08f, .15f, R_BONE), pop();
    if (k == FX_HAIR) { E(R_WOOD, 0, 0, 0, .15f, .13f, .14f, 0); for (int i = 0; i < 14; i++) { float a = i * 2.4f + f; K(R_CARD, cosf(a) * .12f, sinf(i * 1.3f) * .1f, sinf(a) * .12f, cosf(a + .5f) * .20f, sinf(i * 1.3f) * .14f, sinf(a + .5f) * .18f, .018f, .004f, .01f); } }
    if (k == FX_CONE) { turn('x', 20 + f * 50, 0, 0, 0); for (int i = 0; i < 16; i++) { float a = i * .3927f; K(R_GLASS, cosf(a) * .12f, sinf(a) * .12f, 0, cosf(a) * .34f, sinf(a) * .34f, .30f, .04f, .07f, .02f); } }
    if (k == FX_GOO) E(R_GOO, 0, 0, 0, .12f + f * .02f, .12f - f * .02f, .12f, 0), E(R_GREEN, .02f, .02f, .09f, .05f, .05f, .05f, 0);
    if (k == FX_FIRE) { E(R_FLAME, 0, 0, 0, .14f, .14f, .14f, 0), E(R_EMBER, 0, 0, -.04f, .20f, .20f, .16f, 0); for (int i = 0; i < 7; i++) { float a = i * .9f + f * .45f; K(R_EMBER, cosf(a) * .14f, sinf(a) * .14f, 0, cosf(a) * .30f, sinf(a) * .30f, -.05f, .06f, .005f, 0); } }
    if (k == FX_FEATHER) turn('z', f * 30 - 15, 0, 0, 0), K(R_RUBBER, 0, -.14f, 0, 0, .14f, 0, .045f, .015f, 0), K(R_EMBER, 0, -.14f, .02f, 0, .12f, .02f, .015f, .01f, 0);
    if (k == FX_BOOM) { float r = .25f + t * .65f; burnt = t > .3f ? (t - .3f) * 1.1f : 0; for (int i = 0; i < 16; i++) { float a = i * 2.4f, y = 1 - i / 7.5f, q = sqrtf(fmaxf(1 - y * y, 0)); E(t > .6f ? (i & 1 ? R_IRON : R_EMBER) : i % 3 ? R_EMBER : R_FLAME, cosf(a) * q * r * .6f, y * r * .6f, sinf(a) * q * r * .6f, r * .48f, r * .48f, r * .48f, .05f); } }
    if (k == FX_PUFF) { float r = .10f + f * .06f; burnt = f * .25f; for (int i = 0; i < 7; i++) { float a = i * .9f; E(R_COAT, cosf(a) * r, sinf(a) * r + f * .05f, sinf(a * 2) * r, r * .8f, r * .8f, r * .8f, .03f); } }
    if (k == FX_STAR) for (int i = 0; i < 4; i++) push(), turn('z', i * 45 + f * 11, 0, 0, 0), K(R_FLAME, 0, 0, 0, 0, (i & 1 ? .16f : .30f) * (1 - f * .22f), 0, .035f, .003f, 0), K(R_FLAME, 0, 0, 0, 0, -(i & 1 ? .16f : .30f) * (1 - f * .22f), 0, .035f, .003f, 0), pop();
}
static void remains(int foe)            /* no more than what it was made of */
{
    static const int what[FOES] = { R_MOUSE, R_HOUND, R_NAVY, R_RUBBER, R_PIGEON, R_GREEN, R_PURPLE, R_COAT, R_HOUND };
    static const int bits[FOES] = { R_BONE, R_BONE, R_PAPER, R_RED, R_PIGEON, R_LEAF, R_PINK, R_TEAL, R_BONE };
    float s = foe >= 7 ? 2.2f : foe == 0 || foe == 4 || foe == 5 ? .7f : 1.1f;
    for (int i = 0; i < 9; i++) { float a = i * 2.4f, r = s * (.10f + .03f * i); E(what[foe], cosf(a) * r, .03f * s, sinf(a) * r, .12f * s, .045f * s, .10f * s, .03f); }
    for (int i = 0; i < 8; i++) { float a = i * 2.4f + 1, r = s * (.08f + .035f * i); push(), turn('y', i * 50, cosf(a) * r, 0, sinf(a) * r); if (bits[foe] == R_BONE) K(R_BONE, cosf(a) * r, .07f * s, sinf(a) * r, cosf(a) * r + .12f * s, .06f * s, sinf(a) * r, .025f * s, .03f * s, 0); else B(bits[foe], cosf(a) * r, .07f * s, sinf(a) * r, .07f * s, .012f, .045f * s, .006f, 0); pop(); }
    E(R_EMBER, .02f, .06f * s, .05f, .05f * s, .02f * s, .05f * s, 0);
}
/* ---- his own paws. Seen from behind them: x to the left of the picture is above 0. ---- */
static void paw(float x0, float y0, float z0, float x1, float y1, float z1, float claws)
{
    K(R_CAT, x0, y0, z0, x1, y1, z1, .046f, .046f, 0), E(R_CAT, x1, y1 + .008f, z1 + .02f, .074f, .056f, .066f, .02f);
    for (int i = -1; i <= 1; i++) { E(R_CAT, x1 + i * .044f, y1 + .030f - abs(i) * .008f, z1 + .062f, .027f, .034f, .036f, 0); if (claws > 0) K(R_WHITE, x1 + i * .036f, y1 + .012f, z1 + .085f, x1 + i * .040f, y1 + .0f + claws * .03f, z1 + .10f + claws * .07f, .011f, .001f, 0); }
}
static void flash(float x, float y, float z, float r) { for (int i = 0; i < 6; i++) push(), turn('z', i * 30, x, y, z), K(R_EMBER, x, y, z, x, y + r * (i & 1 ? 1.f : .7f), z, r * .3f, .004f, 0), K(R_EMBER, x, y, z, x, y - r * (i & 1 ? 1.f : .7f), z, r * .3f, .004f, 0), pop(); E(R_FLAME, x, y, z - .03f, r * .45f, r * .45f, r * .3f, 0); }
static void weapon(int w, int f)
{
    float back = f == 1 ? -.05f : f == 2 ? -.025f : 0;
    switch (w) {
    case 0:
        if (f == 0) paw(.24f, -.30f, -.25f, .17f, -.10f, .06f, 0), paw(-.24f, -.30f, -.25f, -.17f, -.10f, .06f, 0);
        if (f == 1) paw(.26f, -.34f, -.25f, .20f, -.18f, .04f, 0), paw(-.36f, -.22f, -.25f, -.26f, .10f, .08f, 1);
        if (f == 2) { paw(.26f, -.34f, -.25f, .20f, -.18f, .04f, 0), paw(-.26f, -.30f, -.25f, .02f, .03f, .16f, 1); for (int i = 0; i < 3; i++) for (int k = 0; k < 6; k++) { float a = .3f + k * .16f, b = a + .16f; K(R_FLAME, .02f - sinf(a) * .30f, -.10f + i * .05f + cosf(a) * .20f, .22f, .02f - sinf(b) * .30f, -.10f + i * .05f + cosf(b) * .20f, .22f, .004f + (5 - k) * .0014f, .004f + (4 - k) * .0014f, 0); } }
        if (f == 3) paw(.26f, -.34f, -.25f, .20f, -.18f, .04f, 0), paw(-.16f, -.36f, -.25f, .14f, -.14f, .14f, .6f);
        break;
    case 1:
        push(), move(0, 0, back), turn('x', f == 1 ? -5 : 0, 0, -.1f, 0);
        B(R_STEEL, 0, -.06f, .06f, .055f, .055f, .20f, .025f, 0), B(R_GOLD, 0, -.13f, -.06f, .045f, .04f, .09f, .02f, 0), K(R_IRON, 0, -.055f, .24f, 0, -.055f, .40f, .032f, .028f, 0), K(R_IRON, 0, -.055f, .40f, 0, -.055f, .43f, .042f, .042f, 0), B(R_RED, .058f, -.06f, .08f, .008f, .02f, .06f, .004f, 0), B(R_RED, -.058f, -.06f, .08f, .008f, .02f, .06f, .004f, 0);
        push(), move(0, .045f - (f == 1) * .015f, .02f), turn('z', 0, 0, 0, 0), K(R_BONE, 0, 0, -.10f, 0, 0, .18f, .013f, .012f, 0), E(R_BONE, 0, .005f, .21f, .04f, .035f, .05f, .01f);
        for (int i = 0; i < 5; i++) for (int s = -1; s <= 1; s += 2) K(R_BONE, 0, 0, -.07f + i * .05f, s * (.055f + i * .006f), -.012f, -.10f + i * .05f, .010f, .006f, 0);
        for (int s = -1; s <= 1; s += 2) K(R_BONE, 0, 0, -.10f, s * .06f, .02f, -.16f, .013f, .010f, 0);
        pop(); if (f == 1) flash(0, -.055f, .47f, .13f); pop();
        paw(-.16f, -.32f, -.28f, -.05f, -.17f, -.02f, 0), paw(.20f, -.32f, -.25f, .07f, -.13f, .14f, 0);
        break;
    case 2:
        push(), move(0, f == 3 ? -.05f : 0, back * 1.6f), turn('x', f == 1 ? -12 : f >= 2 ? 10 : 0, 0, -.1f, 0);
        K(R_WOOD, 0, -.18f, -.22f, 0, -.10f, .02f, .055f, .045f, 0), K(R_STEEL, 0, -.07f, -.02f, 0, -.05f, .30f, .055f, .065f, 0), K(R_RED, 0, -.065f, .04f, 0, -.055f, .20f, .068f, .072f, 0), K(R_STEEL, 0, -.05f, .30f, 0, -.045f, .42f, .070f, .125f, .02f), E(R_RUBBER, 0, -.045f, .50f, .10f, .10f, .05f, 0);
        K(R_GOLD, -.075f, -.03f, -.02f, -.075f, .03f, -.05f, .014f, .018f, 0), B(R_PAPER, 0, .01f, .12f, .035f, .008f, .045f, .004f, 0);
        if (f == 1) flash(0, -.045f, .54f, .24f);
        pop(); paw(-.18f, -.34f, -.28f, -.05f, -.20f + (f == 2) * .05f, -.10f, 0), paw(.20f, -.34f, -.25f, .06f, -.15f - (f >= 2) * .04f, .16f, 0);
        break;
    case 3:
        push(), move(-.02f, 0, back * 1.8f), turn('x', f == 1 ? -9 : 0, 0, -.1f, 0);
        K(R_TEAL, 0, -.07f, -.16f, 0, -.04f, .30f, .095f, .095f, 0), K(R_GOLD, 0, -.04f, .30f, 0, -.04f, .33f, .112f, .112f, 0), K(R_GOLD, 0, -.07f, -.02f, 0, -.07f, 0, .102f, .102f, 0), E(R_PINK, 0, .06f, -.06f, .08f, .07f * (f == 1 ? .6f : 1), .10f, .02f), K(R_PINK, 0, .05f, .02f, 0, .0f, .14f, .025f, .02f, .01f);
        if (f != 1) E(R_WOOD, 0, -.03f, .36f, .085f, .085f, .06f, 0); else flash(0, -.03f, .44f, .16f);
        pop(); paw(-.24f, -.34f, -.28f, -.12f, -.17f, .0f, 0), paw(.22f, -.34f, -.25f, .10f, -.14f, .16f, 0);
        break;
    case 4:
        push(), move(-.03f, -.02f, back * .4f);
        K(R_STEEL, 0, -.06f, -.04f, 0, .0f, .26f, .030f, .030f, 0), K(R_GOLD, 0, -.004f, .24f, 0, .004f, .30f, .034f, .026f, 0), E(R_REDGLOW, 0, .012f, .34f, .024f, .024f, .024f, 0), B(R_RED, 0, -.02f, .12f, .012f, .012f, .025f, .005f, 0);
        for (int i = 0; i < 4; i++) for (int k = 0; k < 8; k++) { float a = k * .785f, b = a + .785f; K(f == 1 ? R_REDGLOW : R_WOOD, cosf(a) * .040f, -.04f + i * .012f + sinf(a) * .040f, .02f + i * .05f, cosf(b) * .040f, -.04f + i * .012f + sinf(b) * .040f, .02f + i * .05f, .006f, .006f, 0); }
        if (f == 1) E(R_FLAME, 0, .014f, .36f, .04f, .04f, .03f, 0), E(R_REDGLOW, 0, .014f, .37f, .06f, .06f, .02f, 0);
        pop(); paw(-.20f, -.32f, -.28f, -.06f, -.12f, .02f, 0), paw(.24f, -.36f, -.25f, .17f, -.22f, .02f, 0);
        break;
    case 5:
        for (int i = -4; i <= 4; i++) {
            float t = i * .27f, u = t * 1.25f + (f == 1 ? 0 : sinf(i * 1.7f + f) * .08f), z = f == 1 ? .30f : .06f, l = f == 1 ? .20f : .27f;
            K(R_CAT, 0, -.20f, .0f, sinf(t) * .15f, -.20f + cosf(t) * .17f, .05f, .028f, .034f, 0), K(R_CAT, sinf(t) * .15f, -.20f + cosf(t) * .17f, .05f, sinf(u) * l, -.20f + cosf(u) * (l + .02f), z, .034f, .026f, 0), E(f == 1 ? R_FLAME : i & 1 ? R_BLUE : R_PURPLE, sinf(u) * l * 1.06f, -.20f + cosf(u) * (l + .035f), z + .01f, .030f, .034f, .030f, 0);
        }
        E(R_GOLD, 0, -.20f, 0, .055f, .05f, .05f, 0); if (f == 1) flash(0, -.02f, .34f, .15f);
        paw(-.20f, -.40f, -.28f, -.05f, -.23f, -.02f, 0), paw(.20f, -.40f, -.28f, .05f, -.23f, -.02f, 0);
        break;
    }
}
static void face(int f)                 /* Edwin, for the bottom of the picture */
{
    int hurt = f < 12 ? f / 3 : f == FACE_DEAD ? 3 : 0, look = f < 12 ? f % 3 - 1 : 0;
    turn('y', look * 14, 0, 0, 0), turn('z', f == FACE_OUCH ? 10 : 0, 0, 0, 0), turn('x', f == FACE_DEAD ? 16 : 0, 0, 0, 0);
    E(R_CAT, 0, 0, 0, .20f, .165f, .16f, 0), E(R_CAT, 0, -.24f, -.04f, .17f, .16f, .12f, .03f), E(R_WHITE, 0, -.22f, .075f, .055f, .06f, .03f, 0);
    for (int s = -1; s <= 1; s += 2) {
        float droop = hurt * .02f;
        K(R_CAT, s * .115f, .10f, 0, s * (.165f + droop), .255f - droop, -.01f, .072f, .012f, .02f), K(R_PINK, s * .125f, .12f, .035f, s * (.158f + droop), .215f - droop, .028f, .035f, .006f, 0), E(R_CAT, s * .05f, -.065f, .125f, .06f, .045f, .05f, .02f);
        float open = f == FACE_DEAD || f == FACE_BLINK ? .008f : f == FACE_OUCH ? .062f : f == FACE_MAD ? .034f : f == FACE_GRIN ? .036f : .050f - hurt * .009f;
        E(f == FACE_NIP ? R_GOO : f == FACE_MAD ? R_REDGLOW : R_EYE, s * .082f, .022f, .115f, .054f, open, .05f, 0);
        if (open > .01f) E(R_RUBBER, s * .082f + look * .018f, .020f, .155f, f == FACE_NIP || f == FACE_OUCH ? .032f : .013f, open * .85f, .02f, 0);
        if (f == FACE_MAD || hurt >= 2) K(R_CAT, s * .025f, .055f, .165f, s * .145f, .095f, .115f, .02f, .016f, 0);
        for (int i = 0; i < 3; i++) K(R_WHITE, s * .07f, -.06f - i * .015f, .15f, s * .25f, -.035f - i * .042f + (f == FACE_OUCH) * .05f, .12f, .0055f, .004f, 0);
    }
    E(R_PINK, 0, -.030f, .172f, .024f, .017f, .015f, 0);
    if (f == FACE_OUCH || f == FACE_MAD) { E(R_RED, 0, -.105f, .135f, .042f, .036f, .03f, 0); for (int s = -1; s <= 1; s += 2) K(R_WHITE, s * .024f, -.078f, .165f, s * .024f, -.108f, .168f, .010f, .002f, 0); }
    if (f == FACE_GRIN || f == FACE_NIP) for (int i = -3; i <= 3; i++) E(R_WHITE, i * .017f, -.098f + abs(i) * .006f, .158f - abs(i) * .008f, .010f, .012f, .01f, 0);
    if (hurt >= 1) B(R_PINK, .10f, .12f, .10f, .055f, .016f, .03f, .008f, 0);
    if (hurt >= 2) K(R_REDGLOW, -.15f, .0f, .10f, -.11f, -.07f, .145f, .007f, .004f, 0), K(R_REDGLOW, -.17f, -.02f, .085f, -.13f, -.09f, .13f, .007f, .004f, 0);
    if (hurt >= 3) B(R_PINK, -.07f, .125f, .11f, .016f, .05f, .03f, .008f, 0), E(R_IRON, .13f, -.05f, .13f, .035f, .03f, .02f, 0);
}
static void all_pictures(void)
{
    static const float yaw[S_SIDES] = { 0, 45, 90, 135, 180 };
    for (int b = 0; b < FOES; b++) {
        for (int f = 0; f < S_POSES; f++) for (int d = 0; d < S_SIDES; d++) {
            struct pose p = { f < 4 ? f / 4.f : -1, f == 4 ? .45f : f == 5 ? 1.f : 0, f == 6 };
            unit(), burnt = 0, beasts[b](&p), shoot(yaw[d], 8, 48, 0);
        }
        for (int f = 0; f < 4; f++) { struct pose p = { -1, 0, 1 }; unit(), burnt = .02f + f * .24f, turn('x', -12 - f * 18, 0, 0, 0), beasts[b](&p), shoot(0, 8, 48, 0); }
    }
    burnt = 0;
    for (int k = T_MILK; k < THING_KINDS; k++) for (int f = 0; f < S_PER; f++) unit(), thing_(k, f), shoot(k == T_SARDINE || k == T_BOX ? 25 : 0, k < T_BARREL ? 18 : 10, 48, 0);
    for (int k = S_FX; k < FX_REMAINS; k++) {
        static const int from[] = { FX_LETTER, FX_BONE, FX_HAIR, FX_CONE, FX_GOO, FX_FIRE, FX_FEATHER, FX_BOOM, FX_PUFF, FX_STAR, FX_REMAINS };
        int g = 0; while (k >= from[g + 1]) g++;
        unit(), burnt = 0, effect(from[g], k - from[g]), shoot(g == 1 ? 70 : 0, 0, 48, 0);
    }
    burnt = 0;
    for (int b = 0; b < FOES; b++) unit(), remains(b), shoot(0, 22, 48, 0);
    for (int w = 0; w < WEAPONS; w++) for (int f = 0; f < W_FRAMES; f++) unit(), weapon(w, f), shoot(w == 0 || w == 5 ? 180 : 169, w == 5 ? 13 : 9, 330, .95f);
    for (int f = 0; f < FACES_; f++) unit(), face(f), shoot(0, 4, 72, 0);
    if (npics != S_COUNT) fprintf(stderr, "%d pictures, not %d\n", npics, S_COUNT), exit(1);
}
