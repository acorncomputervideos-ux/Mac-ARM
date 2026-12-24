/*
 * The Bluetooth chip's firmware (btfirm.h). It belongs to the chip's maker,
 * whose licence lets Raspberry Pi hand it out for use with their computers;
 * Ninefold does not carry it. The two files come over a secure connection
 * from Raspberry Pi's "bluez-firmware" on GitHub, and are kept only if they
 * are, bit for bit, the ones Ninefold was tried with.
 */
#include "ui/btfirm.h"
#include "bthost.h"
#include "crypto.h"
#include "errors.h"
#include "kprintf.h"
#include "net.h"
#include "secure.h"
#include "settings.h"
#include "timer.h"
#include "vfs.h"

#define HOST "raw.githubusercontent.com"
#define PLACE "/RPi-Distro/bluez-firmware/bookworm/debian/firmware/broadcom/"

static const struct { const char *name; int size; uint8_t sum[32]; } files[2] = {
    { "BCM4345C5.hcd", 55676, { 0xfb, 0x9f, 0x4e, 0xc2, 0xdf, 0x53, 0x01, 0xbd, 0x35, 0xf4, 0x16, 0x38, 0x4e, 0x10, 0x3c, 0x01,
                                0x2c, 0x59, 0x83, 0x02, 0x4c, 0x49, 0xaa, 0x72, 0xfb, 0xba, 0xf9, 0x01, 0x77, 0x51, 0x2c, 0xaa } },
    { "BCM4345C0.hcd", 63806, { 0x51, 0xc4, 0x5e, 0x77, 0xdd, 0xad, 0x91, 0xa1, 0x9e, 0x96, 0xdc, 0x8f, 0xb7, 0x52, 0x95, 0xb2,
                                0x08, 0x7c, 0x27, 0x99, 0x40, 0xdf, 0x26, 0x34, 0xb2, 0x3b, 0xaf, 0x71, 0xb6, 0xde, 0xa4, 0x2c } },
};
static enum { IDLE, OPEN, ASK, READ } step;
static int which, h = -1, sent, got;
static bool bad;
static uint64_t late;
static char text[96], ask[300];
static uint8_t in[72000];

bool btfirm_busy(void) { return step != IDLE; }
bool btfirm_failed(void) { return bad; }
const char *btfirm_text(void) { return text; }

static void stop(const char *why)
{
    if (h >= 0)
        secure_close(h);
    h = -1;
    step = IDLE;
    bad = why != NULL;
    if (why) {
        ksnprintf(text, sizeof text, "%s.", why);
        text[0] = (char)(text[0] >= 'a' && text[0] <= 'z' ? text[0] - 32 : text[0]);
        kprintf("bt: firmware not fetched: %s\n", text);
    }
}

void btfirm_get(void)
{
    if (step != IDLE)
        return;
    bad = false;
    which = 0;
    if (!net_ready()) {
        stop("Ninefold is not connected to a network");
        return;
    }
    step = OPEN;
    ksnprintf(text, sizeof text, "Fetching the firmware\xE2\x80\xA6");
}

static const char *check(void)          /* the answer is all here: NULL if it is good, and kept */
{
    if (got < 12 || memcmp(in, "HTTP/1.", 7) || memcmp(in + 9, "200", 3))
        return "the file is not where it was";
    int at = 0;
    while (at + 4 <= got && memcmp(in + at, "\r\n\r\n", 4))
        at++;
    at += 4;
    uint8_t sum[32];
    if (got - at != files[which].size)
        return "the file did not come whole";
    sha2(256, in + at, (size_t)(got - at), sum);
    if (memcmp(sum, files[which].sum, 32))
        return "the file is not the one expected, so it was not kept";
    char path[48];
    ksnprintf(path, sizeof path, "/boot/brcm/%s", files[which].name);
    vfs_mkdir("/boot/brcm");
    if (vfs_write_file(path, in + at, (uint32_t)(got - at)))
        return "the file could not be written to the disk";
    kprintf("bt: fetched %s\n", path);
    return NULL;
}

void btfirm_idle(void)
{
    if (step == IDLE)
        return;
    if (step == OPEN) {
        ksnprintf(ask, sizeof ask, "GET " PLACE "%s HTTP/1.1\r\nHost: " HOST "\r\nUser-Agent: Ninefold\r\nAccept: */*\r\nConnection: close\r\n\r\n",
                  files[which].name);
        sent = got = 0;
        late = timer_us() + 60000000;
        if ((h = secure_connect(HOST, 443)) < 0)
            stop("the connection could not be made");
        else
            step = ASK;
        return;
    }
    int st = secure_state(h);
    if (st < 0 || timer_us() > late) {
        stop(st < 0 ? secure_error_text(st) : "there was no answer");
        return;
    }
    if (step == ASK) {
        if (st != 1)
            return;
        int n = secure_send(h, ask + sent, strlen(ask) - (size_t)sent);
        if (n > 0)
            sent += n;
        if (sent == (int)strlen(ask))
            step = READ;
        return;
    }
    int n;
    while ((n = secure_receive(h, in + got, sizeof in - (size_t)got)) > 0 && got + n < (int)sizeof in)
        got += n;
    int have = 0;
    for (int i = 0; i < which; i++)
        have += files[i].size;
    ksnprintf(text, sizeof text, "Fetching the firmware: %d of %d K\xE2\x80\xA6", (have + got) / 1024, (files[0].size + files[1].size) / 1024);
    if (n == E_AGAIN)
        return;
    if (n) {
        stop("the connection broke");
        return;
    }
    const char *why = check();
    if (why) {
        stop(why);
        return;
    }
    stop(NULL);
    if (++which < 2) {
        step = OPEN;
        return;
    }
    text[0] = 0;
    settings_set("bluetooth", "on");
    settings_save();
    bluetooth_turn(true);
}
