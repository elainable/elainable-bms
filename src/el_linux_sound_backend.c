#include "el_system_audio.h"
#include "el_linux.h"
#include "el_linux_snd.h"
#include "el_debug.h"

int el_linux_sound_open(struct el_linux_sound_out *out, struct el_sys_sound_chunk chunk)
{
    const char *id = el_linux_sound_device_get();
    void *pcm;

    if (el_linux_snd_open(&pcm, id, 0))
    {
        debug_error("sound open %s failed", id);
        return 1;
    }

    if (el_linux_sound_chunk_apply(pcm, &chunk))
    {
        el_linux_snd_close(pcm, 0);
        return 1;
    }

    *out = (struct el_linux_sound_out){
        .pcm = pcm,
        .chunk = chunk,
        .underruns = 0,
    };

    return 0;
}

int el_linux_sound_write(struct el_linux_sound_out *out, const struct el_sys_audio_data *data)
{
    return el_linux_snd_write(out->pcm, data->samples, data->frames, out->chunk.channels, &out->underruns);
}

void el_linux_sound_close(struct el_linux_sound_out *out)
{
    el_linux_snd_close(out->pcm, 1);
    out->pcm = NULL;
}
