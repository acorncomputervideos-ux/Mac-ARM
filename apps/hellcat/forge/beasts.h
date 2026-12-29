/*
 * The forge, fifth part (original): who lives down there. Each is built for a
 * pose: walk 0 to 1 (or -1: standing), hit 0 to 1 (how far into it), hurt.
 */
struct pose { float walk, hit, hurt; };
static float swing(const struct pose *p, float at) { return p->walk < 0 ? 0 : sinf((p->walk + at) * 6.28318f); }
#define ABS_(a) ((a) < 0 ? -(a) : (a))
static void hellmouse(const struct pose *p)
{
    float a = swing(p, 0), h = p->hit, bob = fabsf(a) * .03f;
    move(0, bob, 0), turn('x', 8 + h * 22 - p->hurt * 30, 0, .2f, 0);
    E(R_MOUSE, 0, .40f, 0, .20f, .25f, .18f, 0), E(R_BONE, 0, .36f, .07f, .14f, .19f, .13f, .03f);
    for (int s = -1; s <= 1; s += 2) {
        push(), turn('x', s * a * 38, 0, .22f, 0);
        E(R_MOUSE, s * .13f, .20f, .02f, .09f, .13f, .10f, .05f), K(R_PINK, s * .13f, .08f, .02f, s * .14f, .03f, .15f, .04f, .035f, 0), pop();
        push(), turn('x', -s * a * 30 - h * 75, 0, .5f, 0);
        K(R_MOUSE, s * .17f, .50f, .04f, s * .24f, .36f, .20f, .055f, .04f, .04f), E(R_PINK, s * .24f, .34f, .23f, .05f, .05f, .06f, 0);
        for (int c = -1; c <= 1; c++) K(R_BONE, s * .24f + c * .03f, .34f, .27f, s * .24f + c * .035f, .31f, .33f, .012f, .002f, 0);
        pop();
    }
    push(), turn('x', -14 + h * 10, 0, .62f, 0), turn('z', a * 5, 0, .6f, 0);
    E(R_MOUSE, 0, .74f, .02f, .19f, .17f, .18f, .05f), E(R_MOUSE, 0, .69f, .17f, .11f, .09f, .15f, .06f), E(R_PINK, 0, .71f, .33f, .035f, .03f, .03f, 0);
    E(R_RUBBER, 0, .625f - h * .02f, .20f, .07f, .025f + h * .03f, .08f, 0), B(R_BONE, 0, .635f, .275f, .028f, .035f, .01f, .005f, 0);
    for (int s = -1; s <= 1; s += 2) {
        E(R_MOUSE, s * .2f, .92f, -.03f, .14f, .15f, .04f, 0), E(R_PINK, s * .2f, .92f, .005f, .10f, .11f, .02f, 0);
        E(R_REDGLOW, s * .085f, .775f, .155f, .05f, .04f, .04f, 0), K(R_MOUSE, s * .03f, .81f, .19f, s * .15f, .85f, .14f, .022f, .02f, 0);
        K(R_IRON, s * .08f, .88f, .06f, s * .13f, 1.03f, .09f, .03f, .004f, 0);
        for (int w = 0; w < 2; w++) K(R_WHITE, s * .06f, .68f - w * .02f, .27f, s * .26f, .70f - w * .07f, .24f, .005f, .003f, 0);
    }
    pop();
    for (int i = 0; i < 6; i++) K(R_PINK, sinf(i * .8f + a) * .05f, .22f + i * i * .012f, -.14f - i * .07f, sinf(i * .8f + .8f + a) * .05f, .22f + (i + 1) * (i + 1) * .012f, -.21f - i * .07f, .035f - i * .005f, .03f - i * .005f, 0);
}
static void dog_head(float h, int eyes, float tongue)          /* its neck ends at 0,0,0 */
{
    E(R_HOUND, 0, .06f, .10f, .17f, .16f, .19f, .06f), K(R_HOUND, 0, .03f, .2f, 0, 0, .42f, .10f, .075f, .05f), E(R_RUBBER, 0, .055f, .49f, .05f, .04f, .04f, 0);
    push(), turn('x', 14 + h * 26, 0, -.04f, .14f);
    K(R_HOUND, 0, -.10f, .14f, 0, -.10f, .38f, .075f, .05f, 0), E(R_REDGLOW, 0, -.055f, .25f, .05f, .02f, .13f, 0);
    if (tongue > 0) E(R_PINK, 0, -.045f, .36f, .04f, .015f, .10f, 0);
    for (int i = 0; i < 4; i++) for (int s = -1; s <= 1; s += 2) K(R_BONE, s * .055f, -.06f, .24f + i * .05f, s * .055f, .0f + (i == 3) * .03f, .245f + i * .05f, .016f, .003f, 0);
    pop();
    for (int i = 0; i < 4; i++) for (int s = -1; s <= 1; s += 2) K(R_BONE, s * .065f, -.03f, .26f + i * .055f, s * .062f, -.09f - (i == 3) * .05f, .265f + i * .055f, .018f, .003f, 0);
    for (int s = -1; s <= 1; s += 2) {
        E(eyes, s * .085f, .12f, .235f, .042f, .032f, .035f, 0), K(R_HOUND, s * .02f, .15f, .27f, s * .15f, .20f, .19f, .03f, .03f, 0);
        K(R_HOUND, s * .11f, .17f, .04f, s * .19f, .40f, -.04f, .065f, .012f, .03f);
    }
}
static void hellhound(const struct pose *p)
{
    float a = swing(p, 0), b = swing(p, .25f), h = p->hit;
    move(0, fabsf(b) * .05f, 0), turn('x', -h * 16 + p->hurt * 14, 0, .5f, -.4f);
    E(R_HOUND, 0, .70f, .18f, .22f, .25f, .30f, 0), E(R_HOUND, 0, .66f, -.18f, .17f, .19f, .34f, .12f), E(R_HOUND, 0, .70f, -.42f, .17f, .18f, .16f, .08f);
    for (int i = 0; i < 3; i++) for (int s = -1; s <= 1; s += 2) K(R_EMBER, s * .17f, .80f, .06f - i * .10f, s * .185f, .60f, .02f - i * .10f, .010f, .012f, 0);
    for (int s = -1; s <= 1; s += 2) for (int f = 0; f < 2; f++) {
        float z = f ? -.42f : .28f, sw = (s * (f ? -1 : 1) > 0 ? a : -a) * 34;
        push(), turn('x', sw - (f ? 0 : h * 40), 0, .6f, z);
        K(R_HOUND, s * .15f, .62f, z, s * .17f, .34f, z + (f ? -.10f : .02f), .10f, .055f, .05f), K(R_HOUND, s * .17f, .34f, z + (f ? -.10f : .02f), s * .17f, .06f, z + .02f, .05f, .04f, .02f), E(R_HOUND, s * .17f, .045f, z + .07f, .065f, .045f, .10f, .02f);
        for (int c = -1; c <= 1; c++) K(R_BONE, s * .17f + c * .035f, .04f, z + .14f, s * .17f + c * .035f, .015f, z + .20f, .015f, .003f, 0);
        pop();
    }
    for (int i = 0; i < 7; i++) K(i & 1 ? R_FLAME : R_EMBER, 0, .84f - i * .012f, .32f - i * .13f, sinf(i * 2.f + a * 3) * .05f, 1.06f - (i % 3) * .05f, .22f - i * .13f, .05f, .004f, 0);
    K(R_HOUND, 0, .78f, .30f, 0, .98f, .50f, .15f, .12f, .10f), E(R_IRON, 0, .92f, .44f, .17f, .05f, .17f, 0);
    for (int i = -2; i <= 2; i++) K(R_STEEL, sinf(i * .8f) * .16f, .92f, .44f + cosf(i * .8f) * .16f, sinf(i * .8f) * .24f, .92f, .44f + cosf(i * .8f) * .24f, .025f, .002f, 0);
    push(), move(0, 1.0f, .52f), turn('x', h * 6 - 6, 0, 0, 0), dog_head(.25f + h * .9f, R_FLAME, h), pop();
    K(R_HOUND, 0, .78f, -.52f, sinf(a) * .1f, .96f, -.78f, .05f, .02f, .04f), K(R_EMBER, sinf(a) * .1f, .96f, -.78f, sinf(a) * .14f, 1.12f, -.84f, .045f, .004f, 0);
}
static void postman(const struct pose *p)
{
    float a = swing(p, 0), h = p->hit;
    move(0, fabsf(a) * .03f, 0), turn('x', 4 - p->hurt * 18, 0, .9f, 0);
    for (int s = -1; s <= 1; s += 2) {
        push(), turn('x', s * a * 28, 0, .9f, 0);
        K(R_NAVY, s * .10f, .90f, 0, s * .11f, .50f, .03f, .095f, .085f, .02f), push(), turn('x', fmaxf(-s * a, 0) * 40, 0, .5f, .03f), K(R_NAVY, s * .11f, .50f, .03f, s * .11f, .22f, 0, .08f, .085f, .02f), K(R_BONE, s * .11f, .24f, 0, s * .11f, .08f, 0, .03f, .03f, 0), E(R_RUBBER, s * .11f, .05f, .07f, .06f, .055f, .14f, 0), pop(), pop();
    }
    E(R_NAVY, 0, 1.16f, 0, .21f, .28f, .15f, .05f), E(R_NAVY, 0, 1.36f, 0, .26f, .11f, .14f, .06f), B(R_RUBBER, 0, .94f, 0, .19f, .035f, .15f, .03f, 0), B(R_GOLD, 0, .94f, .15f, .035f, .03f, .01f, .005f, 0);
    B(R_BONE, 0, 1.24f, .125f, .075f, .13f, .03f, .02f, 0);                 /* the coat hangs open: ribs */
    for (int i = 0; i < 4; i++) K(R_RUBBER, -.06f, 1.16f + i * .06f, .16f, .06f, 1.16f + i * .06f, .16f, .010f, .010f, 0);
    for (int i = 0; i < 3; i++) for (int s = -1; s <= 1; s += 2) E(R_GOLD, s * .115f, 1.05f + i * .11f, .145f, .017f, .017f, .012f, 0);
    K(R_WOOD, -.2f, 1.44f, .08f, .22f, .98f, .16f, .022f, .022f, 0), B(R_RED, .29f, .86f, .04f, .09f, .15f, .17f, .03f, 0), B(R_PAPER, .29f, 1.02f, .04f, .06f, .06f, .12f, .005f, 0), B(R_PAPER, .31f, 1.04f, .10f, .05f, .07f, .01f, .004f, 0);
    push(), turn('x', a * 24, 0, 1.36f, 0), K(R_NAVY, .27f, 1.38f, 0, .34f, 1.12f, 0, .075f, .06f, .03f), K(R_NAVY, .34f, 1.12f, 0, .32f, .92f, .12f, .058f, .065f, .02f), E(R_BONE, .32f, .86f, .16f, .045f, .06f, .045f, 0), pop();
    push(), turn('x', -a * 24 - h * 150 + (h > .8f ? 80 : 0), 0, 1.38f, 0), K(R_NAVY, -.27f, 1.38f, 0, -.34f, 1.12f, 0, .075f, .06f, .03f), K(R_NAVY, -.34f, 1.12f, 0, -.33f, .92f, .12f, .058f, .065f, .02f), E(R_BONE, -.33f, .86f, .16f, .045f, .06f, .045f, 0);
    B(R_PAPER, -.33f, .80f, .20f, .015f, .07f, .10f, .005f, 0), E(h > 0 ? R_FLAME : R_REDGLOW, -.315f, .80f, .20f, .012f, .025f, .025f, 0);
    if (h > 0 && h < .9f) for (int i = 0; i < 4; i++) K(R_EMBER, -.33f, .76f, .13f + i * .05f, -.33f, .60f + (i & 1) * .05f, .12f + i * .06f, .035f, .004f, 0);
    pop();
    push(), turn('x', -h * 8, 0, 1.5f, 0), turn('z', a * 4, 0, 1.5f, 0);
    K(R_BONE, 0, 1.44f, 0, 0, 1.56f, .01f, .04f, .04f, 0), E(R_BONE, 0, 1.69f, 0, .125f, .14f, .14f, 0), E(R_BONE, 0, 1.60f, .06f, .085f, .07f, .09f, .03f), B(R_BONE, 0, 1.545f - h * .03f, .075f, .06f, .025f, .06f, .015f, 0);
    for (int i = -2; i <= 2; i++) B(R_RUBBER, i * .022f, 1.572f, .15f, .004f, .025f, .01f, .001f, 0);
    for (int s = -1; s <= 1; s += 2) E(R_RUBBER, s * .052f, 1.68f, .115f, .036f, .04f, .03f, 0), E(R_REDGLOW, s * .052f, 1.68f, .137f, .016f, .016f, .012f, 0);
    E(R_RUBBER, 0, 1.63f, .14f, .015f, .022f, .02f, 0), E(R_NAVY, 0, 1.80f, -.01f, .16f, .07f, .17f, .02f), B(R_NAVY, 0, 1.75f, 0, .13f, .035f, .14f, .03f, .02f), E(R_RUBBER, 0, 1.745f, .14f, .12f, .015f, .09f, 0), B(R_GOLD, 0, 1.79f, .15f, .03f, .03f, .01f, .008f, 0);
    pop();
}
static void vacuum(const struct pose *p)
{
    float a = swing(p, 0), h = p->hit;
    turn('z', a * 3, 0, 0, 0), turn('x', -p->hurt * 16, 0, 0, 0);
    for (int s = -1; s <= 1; s += 2) E(R_RUBBER, s * .36f, .20f, -.16f, .07f, .20f, .20f, 0), E(R_STEEL, s * .42f, .20f, -.16f, .03f, .09f, .09f, 0), E(R_RUBBER, s * .24f, .08f, .28f, .05f, .08f, .08f, 0);
    E(R_RED, 0, .42f, 0, .36f, .34f, .42f, 0), E(R_STEEL, 0, .40f, 0, .375f, .045f, .435f, 0), E(R_RED, 0, .74f, -.08f, .22f, .16f, .24f, .10f), K(R_STEEL, 0, .86f, -.22f, 0, .90f, .10f, .025f, .025f, 0);
    B(R_RUBBER, 0, .60f, .33f, .13f, .05f, .05f, .02f, 0);
    for (int s = -1; s <= 1; s += 2) E(R_EYE, s * .15f, .68f, .24f, .085f, .09f, .06f, 0), E(R_RUBBER, s * .13f, .67f, .292f, .025f, .05f, .02f, 0), K(R_RED, s * .04f, .74f, .30f, s * .26f, .84f, .20f, .045f, .04f, 0), K(R_IRON, s * .16f, .86f, .02f, s * .30f, 1.06f, .06f, .06f, .006f, 0);
    float lx = 0, ly = .42f, lz = .38f;                             /* the hose, and what is on the end of it */
    for (int i = 1; i <= 9; i++) { float t = i / 9.f, x = sinf(t * 3 + a * .6f) * .20f * (1 - h * .8f), y = .42f + sinf(t * 3.1f) * (.55f - h * .3f) + t * (.05f + h * .25f), z = .38f + t * (.42f + h * .35f); K(i & 1 ? R_RUBBER : R_IRON, lx, ly, lz, x, y, z, .075f, .075f, 0), lx = x, ly = y, lz = z; }
    push(), move(lx, ly, lz), turn('x', 18 - h * 18, 0, 0, 0);
    B(R_IRON, 0, 0, .08f, .24f, .08f, .10f, .04f, .03f), B(R_REDGLOW, 0, -.01f, .175f, .20f, .045f + h * .02f, .02f, .01f, 0);
    for (int i = -4; i <= 4; i++) K(R_BONE, i * .045f, .055f, .19f, i * .045f, -.005f, .215f, .022f, .002f, 0), K(R_BONE, i * .045f + .02f, -.075f, .19f, i * .045f + .02f, -.015f, .215f, .022f, .002f, 0);
    pop();
    for (int i = 0; i < 7; i++) K(R_RUBBER, sinf(i * .7f + a) * .06f, .40f - i * .045f, -.40f - i * .07f, sinf(i * .7f + .7f + a) * .06f, .355f - i * .045f, -.47f - i * .07f, .022f, .022f, 0);
}
static void pigeon(const struct pose *p)
{
    float a = p->walk < 0 ? 0 : cosf(p->walk * 6.28318f), h = p->hit;
    move(0, .12f - a * .04f, 0), turn('x', 18 - h * 30 - p->hurt * 30, 0, .3f, 0);
    E(R_PIGEON, 0, .30f, -.02f, .17f, .17f, .28f, 0), E(R_PURPLE, 0, .40f, .18f, .12f, .15f, .12f, .08f), E(R_PIGEON, 0, .55f, .26f, .10f, .10f, .11f, .04f), B(R_PIGEON, 0, .28f, -.36f, .10f, .02f, .16f, .015f, .06f), B(R_RUBBER, 0, .28f, -.50f, .10f, .02f, .035f, .01f, 0);
    K(R_BISCUIT, 0, .54f, .35f, 0, .50f - h * .03f, .50f, .035f, .008f, 0), E(R_WHITE, 0, .57f, .36f, .03f, .02f, .025f, 0);
    if (h > 0) E(R_EMBER, 0, .50f, .50f, .05f, .05f, .05f, 0);
    for (int s = -1; s <= 1; s += 2) {
        E(R_REDGLOW, s * .075f, .58f, .305f, .03f, .035f, .035f, 0), K(R_IRON, s * .05f, .63f, .24f, s * .09f, .75f, .22f, .022f, .003f, 0), K(R_PINK, s * .06f, .16f, -.04f, s * .07f, .06f, -.10f, .018f, .015f, 0);
        push(), turn('z', s * a * 52, s * .12f, .38f, 0);
        E(R_PIGEON, s * .34f, .38f, 0, .26f, .035f, .17f, 0), E(R_PIGEON, s * .62f, .38f, -.06f, .20f, .025f, .12f, .03f), E(R_RUBBER, s * .38f, .385f, -.10f, .20f, .03f, .035f, 0);
        for (int i = 0; i < 4; i++) K(R_RUBBER, s * (.62f + i * .05f), .38f, -.08f, s * (.70f + i * .055f), .37f, -.27f + i * .05f, .025f, .012f, 0);
        pop();
    }
}
static void cucumber(const struct pose *p)
{
    float a = swing(p, 0), h = p->hit, fat = 1 + h * .35f;
    move(0, fabsf(a) * .06f, 0), turn('z', a * 9, 0, .1f, 0);
    for (int s = -1; s <= 1; s += 2) {
        push(), turn('x', s * a * 45, 0, .25f, 0), K(R_DKGREEN, s * .08f, .25f, 0, s * .09f, .07f, 0, .035f, .03f, 0), E(R_RED, s * .09f, .05f, .05f, .055f, .05f, .10f, 0), pop();
        push(), turn('x', -s * a * 45, 0, .55f, 0), K(R_DKGREEN, s * .15f * fat, .55f, 0, s * .27f, .42f + h * .3f, .08f, .03f, .025f, 0), E(R_WHITE, s * .28f, .41f + h * .3f, .10f, .045f, .045f, .045f, 0), pop();
    }
    K(R_GREEN, 0, .30f, 0, .03f, .88f, 0, .155f * fat, .14f * fat, 0), E(R_DKGREEN, .03f, 1.01f, 0, .07f, .03f, .07f, .03f);
    for (int i = 0; i < 8; i++) { float t = i * .785f; K(R_DKGREEN, cosf(t) * .152f * fat, .28f, sinf(t) * .152f * fat, .03f + cosf(t) * .137f * fat, .90f, sinf(t) * .137f * fat, .012f, .012f, 0); }
    for (int i = 0; i < 26; i++) { float t = i * 2.4f, y = .30f + i * .023f; E(R_LEAF, .02f + cosf(t) * .155f * fat, y, sinf(t) * .155f * fat, .016f, .016f, .016f, 0); }
    for (int s = -1; s <= 1; s += 2) E(R_WHITE, .02f + s * .06f, .76f, .125f * fat, .05f, .06f, .035f, 0), E(R_REDGLOW, .02f + s * .05f, .75f, .155f * fat, .02f, .028f, .015f, 0), K(R_DKGREEN, .02f + s * .02f, .81f, .15f * fat, .02f + s * .12f, .87f, .11f * fat, .02f, .02f, 0);
    E(R_RUBBER, .01f, .58f, .13f * fat, .085f, .05f + h * .02f, .035f, 0);
    for (int i = -2; i <= 2; i++) K(R_WHITE, .01f + i * .03f, .62f, .155f * fat, .01f + i * .03f, .575f, .16f * fat, .014f, .003f, 0);
    K(R_BISCUIT, .03f, 1.0f, 0, .10f, 1.14f, .02f, .012f, .012f, 0), E(R_FLAME, .10f, 1.16f, .02f, .045f + h * .04f, .055f + h * .04f, .045f, 0), K(R_EMBER, .10f, 1.18f, .02f, .10f, 1.30f, 0, .035f, .003f, 0);
}
static void groomer(const struct pose *p)
{
    float a = swing(p, 0), h = p->hit;
    move(0, fabsf(a) * .04f, 0), turn('x', 5 - p->hurt * 12, 0, 1, 0);
    for (int s = -1; s <= 1; s += 2) push(), turn('x', s * a * 24, 0, .95f, 0), K(R_TEAL, s * .17f, .95f, 0, s * .20f, .50f, .02f, .17f, .13f, .04f), K(R_TEAL, s * .20f, .50f, .02f, s * .20f, .14f, 0, .125f, .11f, .02f), E(R_WHITE, s * .20f, .07f, .08f, .11f, .08f, .20f, 0), pop();
    E(R_TEAL, 0, 1.22f, 0, .40f, .44f, .30f, .08f), E(R_TEAL, 0, 1.62f, 0, .44f, .19f, .22f, .08f), E(R_PINK, 0, 1.16f, .06f, .36f, .46f, .28f, 0), K(R_PINK, -.2f, 1.6f, .18f, -.13f, 1.8f, .06f, .04f, .04f, 0), K(R_PINK, .2f, 1.6f, .18f, .13f, 1.8f, .06f, .04f, .04f, 0), B(R_WHITE, 0, 1.0f, .33f, .14f, .10f, .03f, .02f, 0), B(R_STEEL, .05f, 1.12f, .34f, .015f, .09f, .02f, .008f, 0), B(R_GOLD, -.05f, 1.12f, .34f, .02f, .07f, .02f, .008f, 0);
    push(), turn('x', a * 20 - h * 30, 0, 1.6f, 0), K(R_SKIN, .44f, 1.62f, 0, .56f, 1.26f, .02f, .13f, .10f, .05f), K(R_SKIN, .56f, 1.26f, .02f, .50f, 1.06f, .30f, .10f, .08f, .03f), E(R_SKIN, .50f, 1.05f, .36f, .09f, .09f, .09f, .03f), B(R_WOOD, .50f, 1.05f, .42f, .03f, .03f, .16f, .02f, 0), B(R_WOOD, .50f, 1.05f, .62f, .07f, .035f, .11f, .02f, 0);
    for (int i = 0; i < 9; i++) K(R_STEEL, .45f + (i % 3) * .05f, 1.02f, .55f + i / 3 * .06f, .45f + (i % 3) * .05f, .94f, .55f + i / 3 * .06f, .010f, .008f, 0);
    pop();
    push(), turn('x', -a * 20 - h * 45, 0, 1.6f, 0), K(R_SKIN, -.44f, 1.62f, 0, -.56f, 1.26f, .02f, .13f, .10f, .05f), K(R_SKIN, -.56f, 1.26f, .02f, -.46f, 1.10f, .30f, .10f, .08f, .03f), E(R_SKIN, -.46f, 1.10f, .36f, .09f, .09f, .09f, .03f);
    K(R_PINK, -.46f, 1.0f, .36f, -.46f, 1.16f, .38f, .05f, .05f, 0), K(R_PINK, -.46f, 1.22f, .28f, -.46f, 1.22f, .50f, .11f, .09f, 0), K(R_STEEL, -.46f, 1.22f, .50f, -.46f, 1.22f, .66f, .07f, .06f, 0), E(h > 0 ? R_FLAME : R_REDGLOW, -.46f, 1.22f, .67f, .05f, .05f, .02f + h * .08f, 0);
    pop();
    push(), turn('z', a * 4, 0, 1.8f, 0);
    K(R_SKIN, 0, 1.74f, 0, 0, 1.86f, .02f, .12f, .11f, .06f), E(R_SKIN, 0, 1.98f, .04f, .17f, .19f, .18f, .04f), E(R_SKIN, 0, 1.88f, .09f, .15f, .11f, .14f, .05f), E(R_RUBBER, 0, 1.875f - h * .02f, .20f, .09f, .02f + h * .03f, .04f, 0);
    for (int s = -1; s <= 1; s += 2) E(R_EYE, s * .07f, 2.01f, .195f, .035f, .025f, .02f, 0), K(R_HOUND, s * .02f, 2.03f, .22f, s * .13f, 2.09f, .17f, .022f, .02f, 0), K(R_BONE, s * .05f, 1.86f, .21f, s * .055f, 1.93f, .25f, .02f, .003f, 0), K(R_IRON, s * .12f, 2.10f, .02f, s * .26f, 2.28f, .06f, .05f, .005f, 0), E(R_SKIN, s * .18f, 1.98f, .02f, .03f, .06f, .04f, 0);
    E(R_SKIN, 0, 1.96f, .23f, .035f, .05f, .04f, .02f);
    for (int i = 0; i < 9; i++) E(R_PURPLE, cosf(i * .7f) * .11f, 2.15f + sinf(i * 1.7f) * .02f + (i == 8) * .09f, sinf(i * .7f) * .11f - .03f, .085f, .08f, .085f, .03f);
    pop();
}
static void vet(const struct pose *p)
{
    float a = swing(p, 0), h = p->hit;
    move(0, fabsf(a) * .05f, 0), turn('x', 6 - p->hurt * 8, 0, 1.3f, 0);
    for (int s = -1; s <= 1; s += 2) push(), turn('x', s * a * 20, 0, 1.3f, 0), K(R_TEAL, s * .2f, 1.3f, 0, s * .24f, .65f, .04f, .18f, .13f, .05f), K(R_TEAL, s * .24f, .65f, .04f, s * .24f, .16f, 0, .13f, .10f, .02f), E(R_RUBBER, s * .24f, .08f, .10f, .13f, .09f, .25f, 0), pop();
    E(R_COAT, 0, 1.70f, 0, .44f, .55f, .30f, .06f), E(R_COAT, 0, 2.18f, 0, .56f, .24f, .27f, .10f), K(R_COAT, 0, 1.45f, 0, 0, .75f, -.02f, .40f, .46f, .10f), B(R_TEAL, 0, 1.95f, .235f, .12f, .36f, .06f, .04f, .02f);
    for (int s = -1; s <= 1; s += 2) K(R_COAT, s * .10f, 2.36f, .20f, s * .18f, 1.5f, .33f, .07f, .05f, .02f), B(R_COAT, s * .29f, 1.42f, .32f, .10f, .11f, .03f, .02f, .02f);
    K(R_RUBBER, -.14f, 2.34f, .24f, 0, 1.80f, .36f, .025f, .025f, 0), K(R_RUBBER, .14f, 2.34f, .24f, 0, 1.80f, .36f, .025f, .025f, 0), E(R_STEEL, 0, 1.74f, .37f, .06f, .07f, .03f, 0), B(R_GREEN, -.27f, 1.56f, .35f, .012f, .06f, .012f, .006f, 0), B(R_RED, -.31f, 1.55f, .35f, .012f, .06f, .012f, .006f, 0);
    push(), turn('x', a * 14 - h * 20, 0, 2.2f, 0), K(R_COAT, .56f, 2.20f, 0, .76f, 1.76f, .04f, .16f, .13f, .06f), K(R_COAT, .76f, 1.76f, .04f, .68f, 1.44f, .36f, .13f, .12f, .03f), E(R_TEAL, .68f, 1.42f, .44f, .11f, .11f, .12f, 0);
    K(R_STEEL, .68f, 1.42f, .30f, .68f, 1.42f, .52f, .03f, .03f, 0), K(R_GLASS, .68f, 1.42f, .56f, .68f, 1.42f, .98f, .11f, .11f, 0), K(R_GOO, .68f, 1.42f, .62f, .68f, 1.42f, .90f, .118f, .118f, 0), K(R_STEEL, .68f, 1.42f, .98f, .68f, 1.42f, 1.42f, .035f, .004f, 0), B(R_STEEL, .68f, 1.42f, .50f, .14f, .02f, .03f, .01f, 0), pop();
    push(), turn('x', -a * 14 - h * 60, 0, 2.2f, 0), K(R_COAT, -.56f, 2.20f, 0, -.76f, 1.76f, .04f, .16f, .13f, .06f), K(R_COAT, -.76f, 1.76f, .04f, -.66f, 1.44f, .36f, .13f, .12f, .03f), E(R_TEAL, -.66f, 1.42f, .44f, .11f, .11f, .12f, 0);
    for (int i = 0; i < 12; i++) { float t = i * .5236f; K(R_GLASS, -.66f + cosf(t) * .12f, 1.42f + sinf(t) * .12f, .54f, -.66f + cosf(t) * .34f, 1.42f + sinf(t) * .34f, .82f, .05f, .07f, .03f); }     /* the cone */
    pop();
    push(), turn('z', a * 4, 0, 2.4f, 0), turn('x', h * 8, 0, 2.4f, 0);
    K(R_SKIN, 0, 2.36f, 0, 0, 2.52f, .03f, .11f, .10f, .05f), E(R_SKIN, 0, 2.70f, .04f, .19f, .23f, .20f, .03f), E(R_TEAL, 0, 2.60f, .12f, .165f, .11f, .15f, .02f), K(R_WHITE, -.17f, 2.64f, .08f, .17f, 2.64f, .08f, .02f, .02f, 0);
    for (int i = -3; i <= 3; i++) K(R_BONE, i * .035f, 2.62f, .262f - abs(i) * .012f, i * .035f, 2.565f, .27f - abs(i) * .012f, .018f, .003f, 0);
    for (int s = -1; s <= 1; s += 2) E(R_STEEL, s * .085f, 2.76f, .20f, .075f, .07f, .03f, 0), E(R_REDGLOW, s * .085f, 2.76f, .222f, .055f, .05f, .02f, 0), K(R_IRON, s * .13f, 2.88f, .04f, s * .34f, 3.16f, .10f, .065f, .006f, 0), K(R_WHITE, s * .17f, 2.72f, -.02f, s * .23f, 2.86f, -.08f, .06f, .02f, .02f);
    K(R_RUBBER, -.19f, 2.86f, .08f, .19f, 2.86f, .08f, .03f, .03f, 0), E(R_STEEL, 0, 2.89f, .22f, .08f, .08f, .04f, 0), E(R_FLAME, 0, 2.89f, .25f, .055f, .055f, .025f, 0);
    pop();
}
static void cerberus(const struct pose *p)
{
    float a = swing(p, 0), h = p->hit;
    turn('x', p->hurt * 6 - h * 4, 0, 1, -.8f), move(0, fabsf(a) * .05f, 0);
    E(R_HOUND, 0, 1.55f, .35f, .62f, .62f, .60f, 0), E(R_HOUND, 0, 1.40f, -.45f, .46f, .46f, .75f, .25f), E(R_HOUND, 0, 1.45f, -1.0f, .42f, .42f, .36f, .15f);
    for (int i = 0; i < 5; i++) for (int s = -1; s <= 1; s += 2) K(R_EMBER, s * .42f, 1.70f, .15f - i * .22f, s * .47f, 1.20f, .08f - i * .22f, .018f, .03f, 0);
    for (int s = -1; s <= 1; s += 2) for (int f = 0; f < 2; f++) {
        float z = f ? -1.0f : .55f, sw = (s * (f ? -1 : 1) > 0 ? a : -a) * 24;
        push(), turn('x', sw - (f ? 0 : h * 14), 0, 1.3f, z);
        K(R_HOUND, s * .42f, 1.35f, z, s * .48f, .72f, z + (f ? -.22f : .04f), .27f, .15f, .10f), K(R_HOUND, s * .48f, .72f, z + (f ? -.22f : .04f), s * .48f, .14f, z + .04f, .14f, .12f, .05f), E(R_HOUND, s * .48f, .11f, z + .16f, .20f, .12f, .26f, .05f);
        for (int c = -1; c <= 1; c++) K(R_BONE, s * .48f + c * .11f, .10f, z + .34f, s * .48f + c * .11f, .04f, z + .50f, .045f, .005f, 0);
        pop();
    }
    for (int i = 0; i < 9; i++) K(i & 1 ? R_FLAME : R_EMBER, 0, 2.05f - i * .035f, .45f - i * .2f, sinf(i * 2.f + a * 3) * .12f, 2.50f - (i % 3) * .14f, .25f - i * .2f, .12f, .01f, 0);
    for (int n = -1; n <= 1; n++) {
        float up = n ? 0 : .22f, hh = clamp01(h * 1.3f - (n ? .15f : 0));
        K(R_HOUND, n * .34f, 1.75f, .55f, n * .66f, 2.10f + up, .95f, .33f, .24f, .15f);
        push(), move(n * .54f, 1.98f + up * .8f, .82f), turn('y', n * 34, 0, 0, 0), turn('x', 40, 0, 0, 0), E(R_IRON, 0, 0, 0, .34f, .09f, .34f, 0);
        for (int i = -3; i <= 3; i++) K(R_STEEL, sinf(i * .6f) * .33f, 0, cosf(i * .6f) * .33f, sinf(i * .6f) * .47f, 0, cosf(i * .6f) * .47f, .05f, .004f, 0);
        E(R_GOLD, 0, -.12f, .36f, .09f, .10f, .03f, 0), pop();
        push(), move(n * .68f, 2.16f + up, 1.0f), turn('y', n * 26 + a * 5, 0, 0, 0), turn('x', 4 - hh * 12, 0, 0, 0);
        for (int i = 0; i < 9; i++) xf.R[i] *= 1.0f;
        int from = nparts;
        dog_head(.3f + hh * .9f, n ? R_FLAME : R_REDGLOW, 1);
        for (int i = from; i < nparts; i++) {                       /* the same head, twice the size */
            struct part *q = &part[i];
            for (int k = 0; k < 3; k++) q->c[k] = xf.t[k] + (q->c[k] - xf.t[k]) * 1.9f, q->s[k] *= 1.9f;
            q->r *= 1.9f, q->b *= 1.9f, q->k *= 1.9f;
            if (q->kind == 1) q->R[0] *= 1.9f, q->R[1] *= 3.61f;
        }
        if (hh > .6f) E(R_FLAME, 0, -.10f, .75f, .14f, .12f, .16f, 0);
        pop();
    }
    K(R_HOUND, 0, 1.65f, -1.25f, sinf(a) * .2f, 2.05f, -1.75f, .12f, .06f, .08f), K(R_EMBER, sinf(a) * .2f, 2.05f, -1.75f, sinf(a) * .3f, 2.45f, -1.9f, .11f, .01f, 0);
}
/* five metres across the wings, and it wants your collar */
static void magpie(const struct pose *p)
{
    float a = p->walk < 0 ? 0 : cosf(p->walk * 6.28318f), h = p->hit;
    move(0, .35f - a * .10f, 0), turn('x', 14 - h * 34 - p->hurt * 25, 0, .9f, 0);
    E(R_CAT, 0, .95f, -.05f, .42f, .44f, .70f, 0), E(R_WHITE, 0, .78f, .16f, .40f, .34f, .46f, .05f), E(R_CAT, 0, 1.28f, .50f, .30f, .36f, .28f, .15f), E(R_CAT, 0, 1.62f, .68f, .27f, .27f, .30f, .08f);
    for (int i = -1; i <= 1; i++) K(i ? R_NAVY : R_TEAL, i * .08f, .95f, -.60f, i * .16f, 1.02f - ABS_(i) * .05f, -1.75f + ABS_(i) * .35f, .13f, .05f, .03f);
    K(R_RUBBER, 0, 1.60f, .92f, 0, 1.50f - h * .06f, 1.38f, .115f, .02f, 0), K(R_IRON, 0, 1.53f - h * .10f, .90f, 0, 1.42f - h * .20f, 1.28f, .08f, .015f, 0);
    E(R_GOLD, 0, 1.44f - h * .15f, 1.24f, .10f, .03f, .10f, 0);
    if (h > .8f) E(R_EMBER, 0, 1.46f, 1.12f, .13f, .10f, .13f, 0);
    for (int s = -1; s <= 1; s += 2) {
        E(R_REDGLOW, s * .20f, 1.70f, .84f, .075f, .085f, .08f, 0), E(R_FLAME, s * .225f, 1.71f, .885f, .025f, .05f, .03f, 0), K(R_RUBBER, s * .06f, 1.80f, .92f, s * .27f, 1.88f, .74f, .045f, .03f, 0);
        K(R_IRON, s * .16f, .62f, .05f, s * .20f, .28f, .22f + h * .35f, .06f, .045f, 0);
        for (int i = -1; i <= 1; i++) K(R_IRON, s * .20f, .28f, .22f + h * .35f, s * .20f + i * .12f, .14f, .40f + h * .40f, .04f, .008f, 0);
        push(), turn('z', s * a * 48 + s * h * 18, s * .34f, 1.12f, 0);
        E(R_CAT, s * .80f, 1.12f, 0, .58f, .09f, .40f, .05f), E(R_WHITE, s * 1.22f, 1.13f, -.08f, .40f, .07f, .28f, .04f), E(R_NAVY, s * .85f, 1.16f, -.20f, .46f, .06f, .18f, .02f);
        for (int i = 0; i < 6; i++) K(i & 1 ? R_WHITE : R_RUBBER, s * (1.10f + i * .11f), 1.12f, -.10f, s * (1.25f + i * .15f), 1.08f, -.66f + i * .11f, .065f, .025f, 0);
        pop();
    }
}
static void (*const beasts[])(const struct pose *) = { hellmouse, hellhound, postman, vacuum, pigeon, cucumber, groomer, vet, magpie, cerberus };
