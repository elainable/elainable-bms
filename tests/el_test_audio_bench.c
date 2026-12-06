#ifdef EL_TEST_AUDIO_BENCH

#define _DEFAULT_SOURCE

#include "el_system_audio.h"
#include "el_linux.h"
#include "el_system_sound.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

static void bench(const char *name, double seconds, double buffer_ms)
{
    double begin = now_ms();
    double last = begin;
    double worst = 0;
    double sum = 0;
    long chunks = 0;
    long late = 0;
    int64_t frame = el_sys_audio_schedule_now();

    while (now_ms() - begin < seconds * 1000)
    {
        int64_t f = el_sys_audio_schedule_now();

        if (f != frame)
        {
            double t = now_ms();
            double gap = t - last;

            if (chunks > 0)
            {
                sum += gap;
                worst = gap > worst ? gap : worst;
                late += gap > buffer_ms;
            }

            chunks++;
            last = t;
            frame = f;
        }

        usleep(50);
    }

    printf("%-14s chunks %5ld   mean gap %.3f ms   worst gap %6.3f ms   over buffer %ld\n",
           name, chunks, chunks > 1 ? sum / (chunks - 1) : 0, worst, late);
}

int main(void)
{
    printf("ELAINABLE BMS TEST AUDIO BENCH\n");

    const char *device = getenv("EL_SOUND_DEVICE");
    if (device && device[0])
    {
        el_linux_sound_device_set(device);
    }

    const char *period = getenv("EL_SOUND_PERIOD");

    struct el_sys_sound_chunk chunk = {
        .rate = 48000,
        .channels = 2,
        .period = period && period[0] ? strtoul(period, NULL, 10) : 128,
        .periods = 3,
    };

    if (el_sys_audio_scheduler_init(&chunk) || el_sys_audio_schedule_play())
    {
        printf("failed start scheduler\n");
        return 1;
    }

    double chunk_ms = chunk.period * 1000.0 / chunk.rate;
    double buffer_ms = chunk_ms * chunk.periods;

    printf("device: %s\n", el_linux_sound_device_get());
    printf("chunk: period %lu x %u = %.2f ms per chunk, %.2f ms buffer\n",
           chunk.period, chunk.periods, chunk_ms, buffer_ms);

    struct el_sys_audio_data silence = {
        .samples = calloc((size_t)chunk.rate * 4 * 2, sizeof(int16_t)),
        .frames = chunk.rate * 4,
        .channels = 2,
        .rate = chunk.rate,
    };

    bench("idle", 2, buffer_ms);

    for (int i = 0; i < 64; i++)
    {
        el_sys_audio_schedule_push(&silence, el_sys_audio_schedule_now());
    }
    bench("64 voices", 2, buffer_ms);

    double begin = now_ms();
    int pushes = 0;
    while (now_ms() - begin < 2000)
    {
        pushes += el_sys_audio_schedule_push(&silence, el_sys_audio_schedule_now()) == 0;
        usleep(1000);
    }
    printf("%-14s %d pushes accepted in 2 s while playing\n", "push spam", pushes);
    bench("after spam", 1, buffer_ms);

    el_sys_audio_scheduler_free();
    free(silence.samples);

    printf("done\n");

    return 0;
}

#endif
