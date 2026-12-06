#include "el_linux_snd.h"
#include "el_debug.h"
#include <alsa/asoundlib.h>

int el_linux_snd_open(void **pcm, const char *id, int nonblock)
{
    snd_pcm_t *handle;
    int err = snd_pcm_open(&handle, id, SND_PCM_STREAM_PLAYBACK, nonblock ? SND_PCM_NONBLOCK : 0);

    if (err < 0)
    {
        debug_info("snd open %s: %s", id, snd_strerror(err));
        *pcm = NULL;
        return 1;
    }

    *pcm = handle;

    return 0;
}

void el_linux_snd_close(void *pcm, int drain)
{
    if (!pcm)
    {
        return;
    }

    if (drain)
    {
        snd_pcm_drain(pcm);
    }

    snd_pcm_close(pcm);
}

int el_linux_snd_probe(const char *id)
{
    snd_pcm_t *pcm;

    if (snd_pcm_open(&pcm, id, SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK) < 0)
    {
        return 0;
    }

    snd_pcm_close(pcm);

    return 1;
}

int el_linux_snd_write(void *pcm, const int16_t *samples, long frames, unsigned int channels, unsigned long *underruns)
{
    while (frames > 0)
    {
        snd_pcm_sframes_t n = snd_pcm_writei(pcm, samples, frames);

        if (n < 0)
        {
            if (n == -EPIPE && underruns)
            {
                (*underruns)++;
            }

            if (snd_pcm_recover(pcm, n, 1) < 0)
            {
                debug_error("snd write: %s", snd_strerror(n));
                return 1;
            }

            continue;
        }

        samples += n * channels;
        frames -= n;
    }

    return 0;
}

int el_linux_snd_card_index(const char *card)
{
    return snd_card_get_index(card);
}

static int hw_format(snd_pcm_t *pcm, snd_pcm_hw_params_t *hw, unsigned int rate, unsigned int channels)
{
    snd_pcm_hw_params_any(pcm, hw);

    return snd_pcm_hw_params_set_access(pcm, hw, SND_PCM_ACCESS_RW_INTERLEAVED)
        || snd_pcm_hw_params_set_format(pcm, hw, SND_PCM_FORMAT_S16_LE)
        || snd_pcm_hw_params_set_channels(pcm, hw, channels)
        || snd_pcm_hw_params_set_rate(pcm, hw, rate, 0);
}

int el_linux_snd_hw_min(void *pcm, unsigned int rate, unsigned int channels, unsigned long *min)
{
    snd_pcm_hw_params_t *hw;
    snd_pcm_uframes_t frames = 0;

    snd_pcm_hw_params_alloca(&hw);

    if (hw_format(pcm, hw, rate, channels)
        || snd_pcm_hw_params_get_period_size_min(hw, &frames, NULL) < 0
        || frames == 0)
    {
        return 1;
    }

    *min = frames;

    return 0;
}

int el_linux_snd_hw_apply(void *pcm, unsigned int *rate, unsigned int *channels, unsigned long *period, unsigned int *periods)
{
    snd_pcm_hw_params_t *hw;
    snd_pcm_uframes_t min;

    snd_pcm_hw_params_alloca(&hw);

    if (hw_format(pcm, hw, *rate, *channels) || snd_pcm_hw_params_get_period_size_min(hw, &min, NULL) < 0)
    {
        return 1;
    }

    snd_pcm_uframes_t size = *period < min ? min : *period;
    unsigned int count = *periods;

    if (snd_pcm_hw_params_set_period_size_near(pcm, hw, &size, NULL) < 0
        || snd_pcm_hw_params_set_periods_near(pcm, hw, &count, NULL) < 0
        || snd_pcm_hw_params(pcm, hw) < 0)
    {
        return 2;
    }

    snd_pcm_hw_params_get_rate(hw, rate, NULL);
    snd_pcm_hw_params_get_channels(hw, channels);

    *period = size;
    *periods = count;

    return 0;
}

static void card_devices(int card, snd_ctl_card_info_t *card_info, snd_pcm_info_t *pcm_info, el_linux_snd_device_fn fn, void *user)
{
    char name[16];
    snd_ctl_t *ctl;
    int dev = -1;

    snprintf(name, sizeof(name), "hw:%d", card);

    if (snd_ctl_open(&ctl, name, 0) < 0)
    {
        debug_warn("snd devices: failed open %s", name);
        return;
    }

    if (snd_ctl_card_info(ctl, card_info) < 0)
    {
        debug_warn("snd devices: failed card info %s", name);
        snd_ctl_close(ctl);
        return;
    }

    while (snd_ctl_pcm_next_device(ctl, &dev) == 0 && dev >= 0)
    {
        snd_pcm_info_set_device(pcm_info, dev);
        snd_pcm_info_set_subdevice(pcm_info, 0);
        snd_pcm_info_set_stream(pcm_info, SND_PCM_STREAM_PLAYBACK);

        if (snd_ctl_pcm_info(ctl, pcm_info) < 0)
        {
            continue;
        }

        struct el_linux_snd_device device = {
            .card_id = snd_ctl_card_info_get_id(card_info),
            .card_name = snd_ctl_card_info_get_name(card_info),
            .pcm_name = snd_pcm_info_get_name(pcm_info),
            .device = dev,
        };

        fn(&device, user);
    }

    snd_ctl_close(ctl);
}

void el_linux_snd_devices(el_linux_snd_device_fn fn, void *user)
{
    snd_ctl_card_info_t *card_info;
    snd_pcm_info_t *pcm_info;
    int card = -1;

    snd_ctl_card_info_alloca(&card_info);
    snd_pcm_info_alloca(&pcm_info);

    while (snd_card_next(&card) == 0 && card >= 0)
    {
        card_devices(card, card_info, pcm_info, fn, user);
    }
}
