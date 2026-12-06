#ifdef EL_TEST_LATENCY

#define _DEFAULT_SOURCE

#include "el_system_audio.h"
#include "el_lib_vec.h"
#include "el_linux.h"
#include "el_system_sound.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#define RATE 48000
#define BEAT_FRAMES (RATE / 2)
#define CLICK_FRAMES (RATE / 100)
#define CLICK_KEEP 64

struct latency {
    long long   click_us[CLICK_KEEP];
    int         clicks;
    long long   sum_us;
    long long   min_us;
    long long   max_us;
    int         hits;
};

static volatile sig_atomic_t stop;

static void on_signal(int sig)
{
    (void)sig;
    stop = 1;
}

static long long now_us(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000000LL + tv.tv_usec;
}

static void stamp(char *out, size_t size, long long us)
{
    time_t sec = us / 1000000;
    struct tm tm;
    char hms[16];

    localtime_r(&sec, &tm);
    strftime(hms, sizeof(hms), "%H:%M:%S", &tm);
    snprintf(out, size, "%s.%06lld", hms, us % 1000000);
}

static void on_key(const struct el_sys_input_data *input, void *user)
{
    struct latency *l = user;
    int count = l->clicks < CLICK_KEEP ? l->clicks : CLICK_KEEP;

    if (!input->pressed || !count)
    {
        return;
    }

    long long best = l->click_us[0];
    for (int i = 1; i < count; i++)
    {
        if (llabs(input->time_us - l->click_us[i]) < llabs(input->time_us - best))
        {
            best = l->click_us[i];
        }
    }

    long long diff = input->time_us - best;
    if (llabs(diff) > 250000)
    {
        return;
    }

    l->sum_us += diff;
    l->min_us = l->hits && l->min_us < diff ? l->min_us : diff;
    l->max_us = l->hits && l->max_us > diff ? l->max_us : diff;
    l->hits++;

    char key[32];
    char clk[32];
    long long seen = now_us();

    stamp(key, sizeof(key), input->time_us);
    stamp(clk, sizeof(clk), best);

    printf("hit %3d: key %s  click %s  diff %+7.2f ms  mean %+7.2f ms  (read %.2f ms after press)\n",
           l->hits, key, clk, diff / 1000.0, l->sum_us / 1000.0 / l->hits, (seen - input->time_us) / 1000.0);
}

static void session_env(void)
{
    char value[96];

    snprintf(value, sizeof(value), "/run/user/%d", (int)getuid());
    setenv("XDG_RUNTIME_DIR", value, 1);

    snprintf(value, sizeof(value), "unix:path=/run/user/%d/bus", (int)getuid());
    setenv("DBUS_SESSION_BUS_ADDRESS", value, 1);
}

int main(int argc, char **argv)
{
    printf("ELAINABLE BMS TEST LATENCY\n");

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    el_sys_input_fds keyboards = {0};
    el_linux_input_keyboard_get(&keyboards);

    if (el_linux_root_drop())
    {
        printf("failed root drop\n");
        return 1;
    }

    if (!keyboards.len)
    {
        printf("no keyboard opened, run with sudo\n");
        return 1;
    }

    session_env();

    int alsa_setup = 0;
    for (int i = 1; i < argc; i++)
    {
        if (!strcmp(argv[i], "--alsa-setup"))
        {
            alsa_setup = 1;
        }
        else if (argv[i][0])
        {
            el_linux_sound_device_set(argv[i]);
        }
    }

    if (alsa_setup && el_linux_sound_alsa_setup())
    {
        printf("failed alsa setup\n");
        return 1;
    }

    int16_t click_samples[CLICK_FRAMES * 2];
    for (int i = 0; i < CLICK_FRAMES; i++)
    {
        int level = 8000 * (CLICK_FRAMES - i) / CLICK_FRAMES;
        int16_t s = (int16_t)((i / (RATE / 2000)) % 2 ? -level : level);
        click_samples[i * 2] = s;
        click_samples[i * 2 + 1] = s;
    }

    struct el_sys_audio_data click = {
        .samples = click_samples,
        .frames = CLICK_FRAMES,
        .channels = 2,
        .rate = RATE,
    };

    struct el_sys_sound_chunk chunk = { .rate = RATE, .channels = 2, .period = 128, .periods = 3 };

    if (el_sys_audio_scheduler_init(&chunk) || el_sys_audio_schedule_play())
    {
        printf("failed start scheduler\n");
        el_linux_sound_alsa_release();
        return 1;
    }

    printf("device: %s, chunk %lu x %u\n", el_linux_sound_device_get(), chunk.period, chunk.periods);
    printf("press any key on every click (120 bpm), Ctrl+C to stop\n");

    struct latency l = {0};
    int64_t f0 = el_sys_audio_schedule_now();
    long long t0 = now_us();
    int64_t next = f0 + RATE;
    long long check = t0;
    char start[32];

    stamp(start, sizeof(start), t0);
    printf("start %s at audio frame %lld\n", start, (long long)f0);

    while (!stop)
    {
        long long t = now_us();

        if (t - check >= 5000000)
        {
            int64_t f = el_sys_audio_schedule_now();
            double wall = (t - t0) / 1000.0;
            double audio = (f - f0) * 1000.0 / RATE;

            printf("clock: wall %.1f ms, audio written %.1f ms, audio ahead %+.2f ms\n", wall, audio, audio - wall);
            check = t;
        }

        while (next - el_sys_audio_schedule_now() < RATE)
        {
            el_sys_audio_schedule_push(&click, next);
            l.click_us[l.clicks % CLICK_KEEP] = t0 + (next - f0) * 1000000LL / RATE;
            l.clicks++;
            next += BEAT_FRAMES;
        }

        el_linux_input_poll(&keyboards, 100, on_key, &l);
    }

    el_sys_audio_scheduler_free();
    el_linux_sound_alsa_release();
    el_lib_vec_free(&keyboards);

    if (!l.hits)
    {
        printf("\nno key presses near the clicks\n");
        return 0;
    }

    printf("\nhits %d, mean %+.2f ms, min %+.2f ms, max %+.2f ms\n",
           l.hits, l.sum_us / 1000.0 / l.hits, l.min_us / 1000.0, l.max_us / 1000.0);

    return 0;
}

#endif
