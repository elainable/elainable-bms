#ifdef EL_TEST_AUDIO_WITH_SCHEDULER

#include "el_atd.h"
#include "el_system_audio.h"
#include "el_linux.h"
#include "el_system_sound.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static volatile sig_atomic_t stop;

static void on_signal(int sig)
{
    (void)sig;
    stop = 1;
}

int main(int argc, char **argv)
{
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    printf("ELAINABLE BMS TEST AUDIO WITH SCHEDULER\n");

    const char *file = NULL;
    int alsa_setup = 0;

    for (int i = 1; i < argc; i++)
    {
        if (!strcmp(argv[i], "--alsa-setup"))
        {
            alsa_setup = 1;
        }
        else if (argv[i][0])
        {
            file = argv[i];
        }
    }

    if (!file)
    {
        printf("please set file argument FILE=something.ogg\n");
        return 1;
    }

    const char *device = getenv("EL_SOUND_DEVICE");
    if (device && device[0])
    {
        el_linux_sound_device_set(device);
    }

    struct el_sys_audio_data data;
    if (el_atd_init(file, &data))
    {
        printf("failed load %s\n", file);
        return 1;
    }

    if (alsa_setup && el_linux_sound_alsa_setup())
    {
        printf("failed alsa setup\n");
        free(data.samples);
        return 1;
    }

    struct el_sys_sound_chunk chunk = {
        .rate = data.rate,
        .channels = 2,
        .period = 128,
        .periods = 3,
    };

    if (el_sys_audio_scheduler_init(&chunk) || el_sys_audio_schedule_play())
    {
        printf("failed start scheduler\n");
        el_linux_sound_alsa_release();
        free(data.samples);
        return 1;
    }

    if (alsa_setup && el_linux_pipewire_open(chunk.rate, chunk.channels))
    {
        printf("failed open pipewire sink\n");
    }

    int64_t start = el_sys_audio_schedule_now();
    int64_t end = start + data.frames;

    printf("device: %s\n", el_linux_sound_device_get());
    printf("file: %s (%d Hz, %d ch, %.2f s)\n",
           file, data.rate, data.channels, (double)data.frames / data.rate);
    printf("chunk: %u Hz, %u ch, period %lu x %u\n", chunk.rate, chunk.channels, chunk.period, chunk.periods);

    if (el_sys_audio_schedule_push(&data, start))
    {
        printf("failed push\n");
        el_linux_pipewire_close();
        el_sys_audio_scheduler_free();
        el_linux_sound_alsa_release();
        free(data.samples);
        return 1;
    }

    while (!stop && el_sys_audio_schedule_now() < end)
    {
        sleep(1);
        printf("%.2f / %.2f s\n",
               (double)(el_sys_audio_schedule_now() - start) / data.rate, (double)data.frames / data.rate);
    }

    el_linux_pipewire_close();
    el_sys_audio_scheduler_free();
    el_linux_sound_alsa_release();
    free(data.samples);

    printf("done\n");

    return 0;
}

#endif
