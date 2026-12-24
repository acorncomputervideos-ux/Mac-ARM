/*
 * Kernel side of Bluetooth (docs/BLUETOOTH.md): one thread that wakes the
 * chip, runs the stack in src/bluetooth, and keeps what is paired in
 * /boot/ninefold/bluetooth.txt. Setting: bluetooth = on | off.
 *
 * The chip needs its maker's firmware, which Ninefold may not include:
 * /boot/brcm/BCM4345C5.hcd (Pi 400) or BCM4345C0.hcd (Pi 4). The Bluetooth
 * control panel offers to fetch it ("bluetooth = test": run on an emulated
 * Pi 3 too, whose UARTs are the same); without it the thread leaves the
 * hardware, and the serial console on UART0, alone.
 *
 * NOT TESTED ON HARDWARE.
 */
#include "bthost.h"
#include "audiohost.h"
#include "board.h"
#include "events.h"
#include "heap.h"
#include "hidreport.h"
#include "kprintf.h"
#include "memmap.h"
#include "mutex.h"
#include "net.h"
#include "sched.h"
#include "settings.h"
#include "storage.h"
#include "timer.h"
#include "vfs.h"
#include "drivers/btuart.h"
#include "toolbox/sound.h"

#define KEPT "/boot/ninefold/bluetooth.txt"

static mutex_t snap_mutex = MUTEX_INIT("bluetooth");
static struct bluetooth_status snap;
static enum { R_NONE, R_ON, R_OFF, R_SEARCH, R_CONNECT, R_DISCONNECT, R_FORGET } want[8];
static uint8_t want_addr[8][6];
static int nwant;
static bool running;                    /* the chip is awake */
static volatile bool plays;

void bluetooth_get_status(struct bluetooth_status *s)
{
    mutex_lock(&snap_mutex);
    *s = snap;
    mutex_unlock(&snap_mutex);
}
bool bluetooth_plays(void) { return plays; }

static void request(int what, const uint8_t *addr)
{
    mutex_lock(&snap_mutex);
    if (nwant < 8) {
        if (addr)
            memcpy(want_addr[nwant], addr, 6);
        want[nwant++] = what;
    }
    mutex_unlock(&snap_mutex);
}
void bluetooth_turn(bool on) { request(on ? R_ON : R_OFF, NULL); }
void bluetooth_search(void) { request(R_SEARCH, NULL); }
void bluetooth_connect(const uint8_t a[6]) { request(R_CONNECT, a); }
void bluetooth_disconnect(void) { request(R_DISCONNECT, NULL); }
void bluetooth_forget(const uint8_t a[6]) { request(R_FORGET, a); }

/* ---- what is paired: "address key name", a line each ---- */
static int hexes(const char *s, uint8_t *out, int n)
{
    for (int i = 0; i < 2 * n; i++) {
        int c = s[i], v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (v < 0)
            return 0;
        out[i / 2] = (uint8_t)(i & 1 ? out[i / 2] | v : v << 4);
    }
    return 2 * n;
}

static void load_paired(void)
{
    void *buf;
    uint32_t n;
    bt.npaired = 0;
    if (vfs_read_file(KEPT, &buf, &n, 4096))
        return;
    const char *p = buf, *end = p + n;
    while (p < end && bt.npaired < BT_PAIRED_MAX) {
        const char *e = p;
        while (e < end && *e != '\n')
            e++;
        struct bt_paired *d = &bt.paired[bt.npaired];
        if (e - p >= 12 + 1 + 32 && hexes(p, d->addr, 6) && hexes(p + 13, d->key, 16)) {
            size_t k = 0;
            for (const char *q = p + 46; q < e && k < BT_NAME - 1; q++)
                d->name[k++] = *q;
            d->name[k] = 0;
            bt.npaired++;
        }
        p = e + 1;
    }
    memset(buf, 0, n);
    kfree(buf);
}

static void save_paired(void)
{
    static char text[BT_PAIRED_MAX * 100];
    int n = 0;
    for (int i = 0; i < bt.npaired; i++) {
        const struct bt_paired *d = &bt.paired[i];
        for (int k = 0; k < 6; k++)
            n += ksnprintf(text + n, sizeof text - (size_t)n, "%02x", d->addr[k]);
        text[n++] = ' ';
        for (int k = 0; k < 16; k++)
            n += ksnprintf(text + n, sizeof text - (size_t)n, "%02x", d->key[k]);
        n += ksnprintf(text + n, sizeof text - (size_t)n, " %s\n", d->name);
    }
    vfs_mkdir("/boot/ninefold");
    if (vfs_write_file(KEPT, text, (uint32_t)n))
        kprintf("bt: %s cannot be written\n", KEPT);
    memset(text, 0, sizeof text);
}

/* ---- the chip ---- */
static const char *patch_name(int version) { return version == 0x6119 ? "BCM4345C0.hcd" : "BCM4345C5.hcd"; }

static uint8_t *patch;
static const uint8_t *load_patch(int version, size_t *n)
{
    char path[48];
    uint32_t len;
    void *buf;
    ksnprintf(path, sizeof path, "/boot/brcm/%s", patch_name(version));
    kprintf("bt: chip version %04x, %s\n", (unsigned)version, path);
    if (vfs_read_file(path, &buf, &len, 1024 * 1024))
        return NULL;
    *n = len;
    return patch = buf;
}

static bool have_firmware(void)
{
    struct vfs_dirent d;
    return !vfs_stat("/boot/brcm/BCM4345C5.hcd", &d) || !vfs_stat("/boot/brcm/BCM4345C0.hcd", &d);
}

/* Our own address: the one the Pi's firmware gives it in the device tree;
 * else one made from the Ethernet address, which is as much this computer's. */
static void own_address(uint8_t a[6])
{
    uint32_t n = 0;
    const uint8_t *p = memmap.from_dtb ? fdt_property((const void *)(uintptr_t)memmap.dtb_base, "local-bd-address", &n) : NULL;
    if (p && n == 6 && (p[0] | p[1] | p[2] | p[3] | p[4] | p[5])) {
        memcpy(a, p, 6);
        return;
    }
    const uint8_t *m = net_mac();
    for (int i = 0; i < 6; i++)
        a[5 - i] = m[i];
    for (int i = 0; i < 3; i++)
        a[i] ^= 0xaa;
}

static void sound_goes(bool there)
{
    static const char *name;
    static bool heard;
    if (there == plays)
        return;
    if (there) {
        name = snd_output_name, heard = snd_output;
        snd_output_name = "Bluetooth", snd_output = true;
    } else {
        snd_output_name = name, snd_output = heard;
    }
    plays = there;
}

static void button(int key)
{
    kprintf("bt: button %02x on the headset\n", (unsigned)key);
    if (key == BT_KEY_LOUDER || key == BT_KEY_QUIETER || key == BT_KEY_MUTE)
        event_post(EV_SPECIAL, key == BT_KEY_LOUDER ? HK_LOUDER : key == BT_KEY_QUIETER ? HK_SOFTER : HK_MUTE);
}

static void rest(int ms) { thread_sleep_ms((uint32_t)ms); }

static void turn_on(void)
{
    mutex_lock(&snap_mutex);
    snap.on = snap.starting = true;
    snap.needs_firmware = !have_firmware();
    ksnprintf(snap.note, sizeof snap.note, "%s", snap.needs_firmware ? "The Bluetooth chip needs its firmware" : "Starting the Bluetooth chip");
    mutex_unlock(&snap_mutex);
    if (snap.needs_firmware || running || !btuart_start())
        return;
    static const struct bt_platform here = {
        .send = btuart_send, .receive = btuart_receive, .now = timer_us, .sleep = rest,
        .speed = btuart_speed, .mix = snd_mix, .button = button, .patch = load_patch,
    };
    bt_platform = here;
    load_paired();
    uint8_t a[6];
    own_address(a);
    running = bt_start(a, "Ninefold", 3000000);
    if (patch)
        kfree(patch);
    patch = NULL;
    if (!running)
        btuart_stop();
    else if (bt.npaired)
        bt_connect(bt.paired[0].addr);
}

static void turn_off(void)
{
    if (running) {
        bt_disconnect();
        for (int i = 0; i < 100; i++) {         /* say goodbye properly */
            bt_poll();
            thread_sleep_ms(3);
        }
        sound_goes(false);
        bt_stop();
        btuart_stop();
    }
    running = false;
    mutex_lock(&snap_mutex);
    snap.on = false;
    snap.needs_firmware = !have_firmware();
    mutex_unlock(&snap_mutex);
}

static void snapshot(void)
{
    mutex_lock(&snap_mutex);
    snap.starting = false;
    snap.state = running ? bt.state : BT_OFF;
    snap.searching = running && bt.searching;
    memcpy(snap.addr, bt.addr, 6);
    memcpy(snap.peer, bt.peer, 6);
    ksnprintf(snap.peer_name, sizeof snap.peer_name, "%s", bt.peer_name);
    if (!snap.needs_firmware)
        ksnprintf(snap.note, sizeof snap.note, "%s", bt.failure);
    snap.nfound = running ? bt.nfound : 0;
    memcpy(snap.found, bt.found, sizeof snap.found);
    snap.npaired = bt.npaired;
    for (int i = 0; i < bt.npaired; i++) {
        snap.paired[i] = bt.paired[i];
        memset(snap.paired[i].key, 0, 16);
    }
    snap.news++;
    mutex_unlock(&snap_mutex);
}

static void bt_thread(void *arg)
{
    (void)arg;
    while (storage.state == STORAGE_PROBING)
        thread_sleep_ms(100);
    const char *set = settings_get("bluetooth", NULL);
    if (board.soc != SOC_BCM2711) {             /* a Pi 3: only its emulator, when the tests ask */
        if (!set || strcmp(set, "test"))
            thread_exit();
        mutex_lock(&snap_mutex);
        snap.possible = true;
        mutex_unlock(&snap_mutex);
    }
    thread_sleep_ms(1500);                      /* Wi-Fi, in the same chip, goes first */
    load_paired();
    if (set ? strcmp(set, "off") != 0 : have_firmware())
        turn_on();
    else
        turn_off();
    snapshot();
    unsigned news = bt.news;
    for (;;) {
        mutex_lock(&snap_mutex);
        int what = nwant ? (int)want[0] : R_NONE;
        uint8_t a[6];
        memcpy(a, want_addr[0], 6);
        if (nwant) {
            nwant--;
            memmove(want, want + 1, sizeof want - sizeof want[0]);
            memmove(want_addr, want_addr + 1, sizeof want_addr - 6);
        }
        mutex_unlock(&snap_mutex);
        if (what == R_ON)
            turn_on();
        else if (what == R_OFF)
            turn_off();
        else if (what == R_SEARCH && running)
            bt_search(true);
        else if (what == R_CONNECT && running)
            bt_connect(a);
        else if (what == R_DISCONNECT && running)
            bt_disconnect();
        else if (what == R_FORGET)
            bt_forget(a);
        if (running) {
            bt_poll();
            sound_goes(bt_has_sound());
        }
        if (bt.paired_changed) {
            bt.paired_changed = false;
            save_paired();
        }
        if (what || news != bt.news) {
            news = bt.news;
            snapshot();
        }
        thread_sleep_ms(!running ? 50 : bt.state > BT_IDLE ? 2 : 8);
    }
}

void bluetooth_start(void)
{
    snap.possible = board.soc == SOC_BCM2711;
    if (!snap.possible)
        ksnprintf(snap.note, sizeof snap.note, "Bluetooth is for the Raspberry Pi 4 and 400");
    if (!thread_create("bluetooth", bt_thread, NULL, -1))
        kprintf("bt: cannot create thread\n");
}
