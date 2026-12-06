#include "el_debug.h"
#include "el_linux.h"
#include "el_linux_snd.h"
#include "el_system_sound.h"

int el_linux_sound_chunk_min(const char *id, unsigned int rate, unsigned long *out)
{
    void *pcm;

    if (el_linux_snd_open(&pcm, id, 1))
    {
        return 1;
    }

    int err = el_linux_snd_hw_min(pcm, rate, 2, out);

    el_linux_snd_close(pcm, 0);

    if (err)
    {
        debug_warn("chunk min %s: %u Hz not supported", id, rate);
        return 1;
    }

    return 0;
}

int el_linux_sound_chunk_apply(void *pcm, struct el_sys_sound_chunk *out)
{
    unsigned int rate = out->rate;
    unsigned int channels = out->channels;
    unsigned long period = out->period;
    unsigned int periods = out->periods;
    int err = el_linux_snd_hw_apply(pcm, &rate, &channels, &period, &periods);

    if (err == 1)
    {
        debug_error("chunk apply: %u Hz %u ch not supported", out->rate, out->channels);
        return 1;
    }

    if (err)
    {
        debug_error("chunk apply: period %lu x %u failed", out->period, out->periods);
        return 1;
    }

    out->rate = rate;
    out->channels = channels;
    out->period = period;
    out->periods = periods;

    return 0;
}
