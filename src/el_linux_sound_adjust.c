#include "el_debug.h"
#include "el_linux.h"
#include "el_sound.h"
#include <alsa/asoundlib.h>

static int chunk_hw(snd_pcm_t *pcm, snd_pcm_hw_params_t *hw, unsigned int rate, unsigned int channels)
{
    snd_pcm_hw_params_any(pcm, hw);

    return snd_pcm_hw_params_set_access(pcm, hw, SND_PCM_ACCESS_RW_INTERLEAVED)
        || snd_pcm_hw_params_set_format(pcm, hw, SND_PCM_FORMAT_S16_LE)
        || snd_pcm_hw_params_set_channels(pcm, hw, channels)
        || snd_pcm_hw_params_set_rate(pcm, hw, rate, 0);
}

int el_linux_sound_chunk_min(const char *id, unsigned int rate, unsigned long *out)
{
    snd_pcm_t *pcm;

    if (snd_pcm_open(&pcm, id, SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK) < 0)
    {
        return 1;
    }

    snd_pcm_hw_params_t *hw;
    snd_pcm_hw_params_alloca(&hw);

    snd_pcm_uframes_t min = 0;
    int err = chunk_hw(pcm, hw, rate, 2)
        || snd_pcm_hw_params_get_period_size_min(hw, &min, NULL) < 0
        || min == 0;

    snd_pcm_close(pcm);

    if (err)
    {
        debug_warn("chunk min %s: %u Hz not supported", id, rate);
        return 1;
    }

    *out = min;

    return 0;
}

int el_linux_sound_chunk_apply(void *pcm, struct el_sound_chunk *out)
{
    snd_pcm_hw_params_t *hw;
    snd_pcm_hw_params_alloca(&hw);

    snd_pcm_uframes_t min;

    if (chunk_hw(pcm, hw, out->rate, out->channels)
        || snd_pcm_hw_params_get_period_size_min(hw, &min, NULL) < 0)
    {
        debug_error("chunk apply: %u Hz %u ch not supported", out->rate, out->channels);
        return 1;
    }

    snd_pcm_uframes_t period = out->period < min ? min : out->period;
    unsigned int periods = out->periods;

    if (snd_pcm_hw_params_set_period_size_near(pcm, hw, &period, NULL) < 0
        || snd_pcm_hw_params_set_periods_near(pcm, hw, &periods, NULL) < 0
        || snd_pcm_hw_params(pcm, hw) < 0)
    {
        debug_error("chunk apply: period %lu x %u failed", out->period, out->periods);
        return 1;
    }

    snd_pcm_hw_params_get_rate(hw, &out->rate, NULL);
    snd_pcm_hw_params_get_channels(hw, &out->channels);

    out->period = period;
    out->periods = periods;

    return 0;
}
