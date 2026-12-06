#include "el_atd.h"
#include "el_lib_math.h"
#include "el_debug.h"
#include <stdlib.h>

#define EL_ATD_PERIOD_BUFFER 4096

static sf_count_t atd_quant(SNDFILE *sf, const SF_INFO *info, int16_t *out)
{
    float *buf = malloc(EL_ATD_PERIOD_BUFFER  * info->channels * sizeof(float));
    sf_count_t total = 0;

    if (!buf)
    {
        return -1;
    }

    while (total < info->frames)
    {
        sf_count_t want = info->frames - total;
        if (want > EL_ATD_PERIOD_BUFFER)
        {
            want = EL_ATD_PERIOD_BUFFER;
        }

        sf_count_t got = sf_readf_float(sf, buf, want);
        if (got <= 0)
        {
            debug_warn("failed atd quant read buffer");
            break;
        }

        for (sf_count_t i = 0; i < got * info->channels; i++)
        {
            float v = buf[i] * 32767.0f;

            out[total * info->channels + i] = (int16_t)el_lib_math_clamp(v, -32768.0f, 32767.0f);
        }

        total += got;
    }

    free(buf);

    return total;
}

int el_atd_init(const char *path, struct el_sys_audio_data *out)
{
    SF_INFO info = {0};
    SNDFILE *sf = sf_open(path, SFM_READ, &info);

    if (!sf)
    {
        debug_error("sf_open %s: %s", path, sf_strerror(NULL));
        return 1;
    }

    out->samples = malloc((size_t)info.frames * info.channels * sizeof(int16_t));
    if (!out->samples)
    {
        debug_error("atd %s: out of memory (samples)", path);
        sf_close(sf);
        return 1;
    }

    out->frames = atd_quant(sf, &info, out->samples);
    if (out->frames < 0)
    {
        debug_error("atd %s: out of memory (decode buffer)", path);
        free(out->samples);
        out->samples = NULL;
        sf_close(sf);
        return 1;
    }

    out->channels = info.channels;
    out->rate = info.samplerate;

    sf_close(sf);

    return 0;
}
