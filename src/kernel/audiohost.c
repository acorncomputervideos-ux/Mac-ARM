/*
 * Kernel side of sound: the Sound Manager's hooks (a lock shared with
 * the mixer, waiting, the running program) and one thread that runs the
 * mixer in real time.
 *
 * With an output (HDMI on the Pi 4 / Pi 400: drivers/hdmi_audio.c) the
 * thread keeps the output's buffers full. Without one, the mixer still
 * runs at 44.1 kHz and its output is dropped, so that sounds take as
 * long, waits end and callbacks come as they would if they were heard.
 */
#include "audiohost.h"
#include "board.h"
#include "bthost.h"
#include "kprintf.h"
#include "mutex.h"
#include "sched.h"
#include "timer.h"
#include "drivers/hdmi_audio.h"
#include "toolbox/sound.h"
#include "toolbox/process.h"

const char *audio_status = "starting";
static mutex_t snd_mutex = MUTEX_INIT("sound");

static void lock(void) { mutex_lock(&snd_mutex); }
static void unlock(void) { mutex_unlock(&snd_mutex); }
static void wait(void) { thread_sleep_ms(5); }
static uint32_t owner(void) { return (uint32_t)proc_current() + 1; }

static void silent_output(void)
{
    static int16_t buf[2 * 441];
    uint64_t start = timer_us(), done = 0;
    for (;;) {
        uint64_t due = (timer_us() - start) * SND_RATE / 1000000;
        while (done + 441 <= due) {
            if (!bluetooth_plays())     /* (it mixes them itself) */
                snd_mix(buf, 441);
            done += 441;
        }
        thread_sleep_ms(10);
    }
}

static void audio_thread(void *arg)
{
    (void)arg;
    if (board.soc == SOC_BCM2711 && hdmi_audio_start(SND_RATE)) {
        snd_output = true;
        snd_output_name = "HDMI";
        audio_status = "HDMI";
        hdmi_audio_run();               /* does not return */
    }
    audio_status = board.soc == SOC_BCM2711 ? "HDMI sound did not start (ninefold/log.txt says why)"
                                            : "not available on this board";
    kprintf("audio: %s; sounds play silently\n", audio_status);
    silent_output();
}

void audio_start(void)
{
    snd_platform.lock = lock;
    snd_platform.unlock = unlock;
    snd_platform.wait = wait;
    snd_platform.owner = owner;
    if (!thread_create("audio", audio_thread, NULL, -1))
        kprintf("audio: cannot create thread\n");
}
