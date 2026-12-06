#ifdef EL_TEST_SCHEDULE

#include "el_atd.h"
#include "el_linux.h"
#include "el_system_sound.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    printf("ELAINABLE BMS TEST SCHEDULE\n");

    if (argc < 2 || !argv[1][0])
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
    if (el_atd_init(argv[1], &data))
    {
        printf("failed load %s\n", argv[1]);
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
        free(data.samples);
        return 1;
    }

    printf("chunk: %u Hz, %u ch, period %lu x %u\n", chunk.rate, chunk.channels, chunk.period, chunk.periods);

    int64_t now = el_sys_audio_schedule_now();
    el_sys_audio_schedule_push(&data, now);
    el_sys_audio_schedule_push(&data, now + chunk.rate);
    printf("pushed at frame %lld and %lld\n", (long long)now, (long long)(now + chunk.rate));

    for (int i = 1; i <= 3; i++)
    {
        sleep(1);
        printf("%d s: frame %lld\n", i, (long long)el_sys_audio_schedule_now());
    }

    el_sys_audio_scheduler_free();
    free(data.samples);

    printf("done\n");

    return 0;
}

#endif
