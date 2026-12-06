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

#define MIXER_GAIN_ONE 65536

struct mixer {
    snd_mixer_t         *handle;
    snd_mixer_elem_t    *elem;
    long                min;
    long                max;
    int                 db;
    long                saved;
    int                 saved_switch;
};

static const char *mixer_names[] = { "Master", "PCM", "Speaker", "Headphone", "Front", "Digital" };

static float mixer_log2(float x)
{
    union {
        float       f;
        uint32_t    i;
    } u = { x };
    float exponent = (float)((int)((u.i >> 23) & 255) - 127);

    u.i = (u.i & 0x7FFFFF) | 0x3F800000;

    return exponent + (-0.34484843f * u.f + 2.02466578f) * u.f - 0.67487759f;
}

static int mixer_usable(snd_mixer_elem_t *e)
{
    return snd_mixer_selem_is_active(e) && snd_mixer_selem_has_playback_volume(e);
}

static snd_mixer_elem_t *mixer_find(snd_mixer_t *handle)
{
    for (size_t i = 0; i < sizeof(mixer_names) / sizeof(mixer_names[0]); i++)
    {
        for (snd_mixer_elem_t *e = snd_mixer_first_elem(handle); e; e = snd_mixer_elem_next(e))
        {
            if (mixer_usable(e) && !strcmp(snd_mixer_selem_get_name(e), mixer_names[i]))
            {
                return e;
            }
        }
    }

    for (snd_mixer_elem_t *e = snd_mixer_first_elem(handle); e; e = snd_mixer_elem_next(e))
    {
        if (mixer_usable(e))
        {
            return e;
        }
    }

    return NULL;
}

int el_linux_snd_mixer_open(void **mixer, const char *card)
{
    char name[64];
    struct mixer *m = calloc(1, sizeof(*m));

    *mixer = NULL;

    if (!m)
    {
        return 1;
    }

    snprintf(name, sizeof(name), "hw:CARD=%s", card);

    if (snd_mixer_open(&m->handle, 0) < 0)
    {
        free(m);
        return 1;
    }

    if (snd_mixer_attach(m->handle, name) < 0 || snd_mixer_selem_register(m->handle, NULL, NULL) < 0 ||
        snd_mixer_load(m->handle) < 0 || !(m->elem = mixer_find(m->handle)))
    {
        snd_mixer_close(m->handle);
        free(m);
        debug_warn("mixer %s: no playback volume", name);
        return 1;
    }

    m->db = snd_mixer_selem_get_playback_dB_range(m->elem, &m->min, &m->max) >= 0 && m->max > m->min;

    if (m->db)
    {
        snd_mixer_selem_get_playback_dB(m->elem, SND_MIXER_SCHN_FRONT_LEFT, &m->saved);
    }
    else
    {
        snd_mixer_selem_get_playback_volume_range(m->elem, &m->min, &m->max);
        snd_mixer_selem_get_playback_volume(m->elem, SND_MIXER_SCHN_FRONT_LEFT, &m->saved);
    }

    m->saved_switch = 1;

    if (snd_mixer_selem_has_playback_switch(m->elem))
    {
        snd_mixer_selem_get_playback_switch(m->elem, SND_MIXER_SCHN_FRONT_LEFT, &m->saved_switch);
    }

    debug_info("mixer %s: \"%s\" %s %ld..%ld", name, snd_mixer_selem_get_name(m->elem), m->db ? "dB" : "raw", m->min, m->max);
    *mixer = m;

    return 0;
}

void el_linux_snd_mixer_gain(void *mixer, int gain)
{
    struct mixer *m = mixer;
    float volume = (float)gain / MIXER_GAIN_ONE;
    long level;

    if (!m)
    {
        return;
    }

    if (snd_mixer_selem_has_playback_switch(m->elem))
    {
        snd_mixer_selem_set_playback_switch_all(m->elem, gain > 0);
    }

    if (gain <= 0)
    {
        level = m->min;
    }
    else if (m->db)
    {
        level = (long)(2000 * 0.30103f * mixer_log2(volume));
    }
    else
    {
        level = m->min + (long)((float)(m->max - m->min) * (volume > 1 ? 1 : volume));
    }

    level = level < m->min ? m->min : level > m->max ? m->max : level;

    if (m->db)
    {
        snd_mixer_selem_set_playback_dB_all(m->elem, level, 0);
    }
    else
    {
        snd_mixer_selem_set_playback_volume_all(m->elem, level);
    }
}

void el_linux_snd_mixer_close(void *mixer)
{
    struct mixer *m = mixer;

    if (!m)
    {
        return;
    }

    if (m->db)
    {
        snd_mixer_selem_set_playback_dB_all(m->elem, m->saved, 0);
    }
    else
    {
        snd_mixer_selem_set_playback_volume_all(m->elem, m->saved);
    }

    if (snd_mixer_selem_has_playback_switch(m->elem))
    {
        snd_mixer_selem_set_playback_switch_all(m->elem, m->saved_switch);
    }

    snd_mixer_close(m->handle);
    free(m);
}
