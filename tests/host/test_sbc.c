/* The Bluetooth sound code: raw 44.1 kHz stereo in, SBC out (for ffmpeg to
 * take apart: test_bluetooth.py says how near it comes), and rubbish. */
#include <stdio.h>
#include <stdlib.h>
#include "bluetooth/sbc.c"
int main(int n, char **a)
{
    static struct sbc s;
    int16_t pcm[2 * SBC_SAMPLES];
    uint8_t out[SBC_FRAME_MAX];
    if (n == 4) {
        FILE *in = fopen(a[1], "rb"), *to = fopen(a[2], "wb");
        sbc_start(&s);
        while (fread(pcm, 4, SBC_SAMPLES, in) == SBC_SAMPLES)
            fwrite(out, 1, (size_t)sbc_encode(&s, pcm, atoi(a[3]), out), to);
        fclose(in), fclose(to);
        return 0;
    }
    int bad = 0;
    for (int r = 0; r < 20000; r++) {           /* the loudest and oddest there is */
        for (int i = 0; i < 2 * SBC_SAMPLES; i++)
            pcm[i] = r % 3 == 0 ? (int16_t)rand() : rand() & 1 ? 32767 : -32768;
        if (r % 7 == 0)
            memset(pcm, 0, sizeof pcm);
        int pool = 2 + rand() % 52;
        bad += sbc_encode(&s, pcm, pool, out) != SBC_FRAME(pool);
    }
    printf("test_sbc: 20000 frames of noise, %d failures\n", bad);
    return bad != 0;
}
