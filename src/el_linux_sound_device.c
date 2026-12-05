#define _DEFAULT_SOURCE /* popen */

#include "el_debug.h"
#include "el_linux.h"
#include <alsa/asoundlib.h>
#include <string.h>

static char el_linux_sound_device_id[64] = "default";
static int el_linux_sound_device_ready = 0;

const char *el_linux_sound_device_get(void)
{
    if (!el_linux_sound_device_ready)
    {
        el_linux_sound_device_ready = 1;
#ifdef EL_ENABLE_ALSA
        char hw[64];

        if (el_linux_sound_default_hw(hw, sizeof(hw)) == 0)
        {
            strcpy(el_linux_sound_device_id, hw);
            debug_info("default sound device: %s", hw);
        }
        else
        {
            debug_warn("default hw not found, using default");
        }
#endif
    }

    return el_linux_sound_device_id;
}

int el_linux_sound_device_set(const char *id)
{
    if (!id || !id[0] || strlen(id) >= sizeof(el_linux_sound_device_id))
    {
        debug_error("set sound device: invalid id");
        return 1;
    }

    strcpy(el_linux_sound_device_id, id);
    el_linux_sound_device_ready = 1;
    debug_info("set sound device: %s", el_linux_sound_device_id);

    return 0;
}

int el_linux_sound_devices_init(el_linux_sound_devices *out)
{
    snd_ctl_card_info_t *card_info;
    snd_pcm_info_t *pcm_info;

    int card_id = -1;

    snd_ctl_card_info_alloca(&card_info);
    snd_pcm_info_alloca(&pcm_info);

    struct el_linux_sound_device def = {
        "default",
        "System default (shared)"
    };
    el_vec_push(out, def);

    while (snd_card_next(&card_id) == 0 && card_id >= 0)
    {
        char ctl_name[16];
        snd_ctl_t *ctl;
        int dev = -1;

        snprintf(ctl_name, sizeof(ctl_name), "hw:%d", card_id);

        if (snd_ctl_open(&ctl, ctl_name, 0) < 0)
        {
            debug_warn("failed open sound device: %s", ctl_name);
            continue;
        }

        if (snd_ctl_card_info(ctl, card_info) < 0)
        {
            debug_warn("failed get info sound device: %s", ctl_name);
            snd_ctl_close(ctl);
            continue;
        }

        while (snd_ctl_pcm_next_device(ctl, &dev) == 0 && dev >= 0)
        {
            struct el_linux_sound_device d;

            snd_pcm_info_set_device(pcm_info, dev);
            snd_pcm_info_set_subdevice(pcm_info, 0);
            snd_pcm_info_set_stream(pcm_info, SND_PCM_STREAM_PLAYBACK);

            if (snd_ctl_pcm_info(ctl, pcm_info) < 0)
            {
                debug_warn("failed pcm info: %s", ctl_name);
                continue;
            }

            snprintf(
                d.id,
                sizeof(d.id),
                "hw:CARD=%s,DEV=%d",
                snd_ctl_card_info_get_id(card_info),
                dev
            );
            snprintf(
                d.name,
                sizeof(d.name),
                "%s - %s",
                snd_ctl_card_info_get_name(card_info),
                snd_pcm_info_get_name(pcm_info)
             );

            debug_info("loaded sound device: %s", d.name);

            el_vec_push(out, d);
        }

        snd_ctl_close(ctl);
    }

    return 0;
}

int el_linux_sound_default_hw(char *out, size_t size)
{
    FILE *p = popen("wpctl inspect @DEFAULT_AUDIO_SINK@ 2>/dev/null", "r");

    if (!p)
    {
        debug_warn("not found default sound device");
        return 1;
    }

    char line[256];
    char card[64] = "";
    int dev = -1;

    while (fgets(line, sizeof(line), p))
    {
        sscanf(line, " alsa.id = \"%63[^\"]\"", card);
        sscanf(line, " alsa.device = \"%d\"", &dev);
    }

    pclose(p);

    if (!card[0] || dev < 0)
    {
        return 1;
    }

    snprintf(out, size, "hw:CARD=%s,DEV=%d", card, dev);
    debug_info("default sound car is: %s", card);
    debug_info("default sound device is: %d", dev);

    return 0;
}

