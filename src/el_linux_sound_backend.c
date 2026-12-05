#include "el_audio.h"
#include "el_linux.h"
#include "el_debug.h"
#include <stdint.h>
#include <alsa/asoundlib.h>

int el_linux_sound_open(struct el_linux_sound_out *out, struct el_sound_chunk chunk)
{
    const char *id = el_linux_sound_device_get();
    snd_pcm_t *pcm;
    int err = snd_pcm_open(&pcm, id, SND_PCM_STREAM_PLAYBACK, 0);

    if (err < 0)
    {
        debug_error("sound open %s: %s", id, snd_strerror(err));
        return 1;
    }

    if (el_linux_sound_chunk_apply(pcm, &chunk))
    {
        snd_pcm_close(pcm);
        return 1;
    }

    *out = (struct el_linux_sound_out){
        .pcm = pcm,
        .chunk = chunk,
        .underruns = 0,
    };

    return 0;
}

int el_linux_sound_write(struct el_linux_sound_out *out, const struct el_audio_data *data)
{
    const int16_t *samples = data->samples;
    sf_count_t frames = data->frames;

    while (frames > 0)
    {
        snd_pcm_sframes_t n = snd_pcm_writei(out->pcm, samples, frames);

        if (n < 0)
        {
            if (n == -EPIPE)
            {
                out->underruns++;
            }

            if (snd_pcm_recover(out->pcm, n, 1) < 0)
            {
                debug_error("sound write: %s", snd_strerror(n));
                return 1;
            }

            continue;
        }

        samples += n * out->chunk.channels;
        frames -= n;
    }

    return 0;
}

void el_linux_sound_close(struct el_linux_sound_out *out)
{
    if (!out->pcm)
    {
        return;
    }

    snd_pcm_drain(out->pcm);
    snd_pcm_close(out->pcm);

    out->pcm = NULL;
}
