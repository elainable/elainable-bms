#ifdef EL_TEST_LINUX_AUDIO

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

    printf("ELAINABLE BMS TEST LINUX AUDIO\n");

    const char *device = getenv("EL_SOUND_DEVICE");
    if (device && device[0])
    {
        el_linux_sound_device_set(device);
    }

    struct el_sys_audio_data data = {0};
    int has_file = argc > 1 && argv[1][0];

    if (has_file && el_atd_init(argv[1], &data))
    {
        printf("failed load %s\n", argv[1]);
        return 1;
    }

    struct el_sys_sound_chunk chunk = {
        .rate = has_file ? data.rate : 48000,
        .channels = 2,
        .period = 128,
        .periods = 3,
    };

    if (el_sys_audio_scheduler_init(&chunk) || el_sys_audio_schedule_play())
    {
        printf("failed start scheduler\n");
        free(data.samples);
        return 1;
    }

    if (el_linux_pipewire_open(chunk.rate, chunk.channels))
    {
        printf("failed open pipewire sink\n");
        el_sys_audio_scheduler_free();
        free(data.samples);
        return 1;
    }

    printf("device: %s\n", el_linux_sound_device_get());
    printf("chunk: %u Hz, %u ch, period %lu x %u\n", chunk.rate, chunk.channels, chunk.period, chunk.periods);
    printf("sink: play into it with: pw-play --target elainable-bms some.wav\n");

    if (!strcmp(el_linux_sound_device_get(), "default"))
    {
        printf("warning: output is default, do not select Elainable BMS as system output\n");
    }

    if (has_file)
    {
        el_sys_audio_schedule_push(&data, el_sys_audio_schedule_now());
    }

    for (int i = 1; i <= 10 && !stop; i++)
    {
        sleep(1);
        printf("%d s: frame %lld\n", i, (long long)el_sys_audio_schedule_now());
    }

    el_linux_pipewire_close();
    el_sys_audio_scheduler_free();
    free(data.samples);

    printf("done\n");

    return 0;
}

#endif
