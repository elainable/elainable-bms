#include "el_sound.h"
#ifdef EL_TEST_LINUX_SOUND_ADJUST

#include "el_linux.h"
#include <alsa/asoundlib.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    printf("ELAINABLE BMS TEST LINUX SOUND ADJUST\n");

    const char *device = getenv("EL_SOUND_DEVICE");
    if (device && device[0])
    {
        el_linux_sound_device_set(device);
    }
    device = el_linux_sound_device_get();

    const char *period = getenv("EL_SOUND_PERIOD");
    const char *periods = getenv("EL_SOUND_PERIODS");

    struct el_sound_chunk sound_chunk = {
        .rate = 48000,
        .channels = 2,
        .period = period && period[0] ? strtoul(period, NULL, 10) : 128,
        .periods = periods && periods[0] ? strtoul(periods, NULL, 10) : 3,
    };

    printf("device: %s\n", device);
    printf("ask: %u Hz, %u ch, period %lu x %u\n", sound_chunk.rate, sound_chunk.channels, sound_chunk.period, sound_chunk.periods);

    unsigned long min;
    if (el_linux_sound_chunk_min((void*)device, sound_chunk.rate, &min) == 0)
    {
        printf("min: period %lu (%.2f ms)\n", min, min * 1000.0 / sound_chunk.rate);
    }

    snd_pcm_t *pcm;
    if (snd_pcm_open(&pcm, device, SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK) < 0)
    {
        printf("can not open %s\n", device);
        return 1;
    }

    if (el_linux_sound_chunk_apply(pcm, &sound_chunk))
    {
        printf("adjust failed\n");
        snd_pcm_close(pcm);
        return 1;
    }

    printf("got: %u Hz, %u ch, period %lu x %u = %lu frames (%.2f ms)\n",
           sound_chunk.rate, sound_chunk.channels, sound_chunk.period, sound_chunk.periods, sound_chunk.period * sound_chunk.periods,
           sound_chunk.period * sound_chunk.periods * 1000.0 / sound_chunk.rate);

    snd_pcm_close(pcm);

    return 0;
}

#endif
