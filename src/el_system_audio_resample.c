#include "el_system_audio.h"
#include <stdlib.h>

int el_sys_audio_resample(struct el_sys_audio_data *data, int rate)
{
    if (data->rate == rate)
    {
        return 0;
    }

    if (data->rate <= 0 || rate <= 0 || data->frames <= 0)
    {
        return 1;
    }

    int ch = data->channels;
    sf_count_t frames = data->frames * rate / data->rate;
    int16_t *out = malloc((size_t)frames * ch * sizeof(int16_t) + 1);

    if (!out)
    {
        return 1;
    }

    int64_t step = ((int64_t)data->rate << 32) / rate;
    int64_t pos = 0;

    for (sf_count_t f = 0; f < frames; f++, pos += step)
    {
        sf_count_t i = pos >> 32;
        sf_count_t j = i + 1 < data->frames ? i + 1 : i;
        int t = (int)((pos >> 17) & 0x7fff);
        const int16_t *pa = data->samples + i * ch;
        const int16_t *pb = data->samples + j * ch;
        int16_t *po = out + f * ch;

        for (int c = 0; c < ch; c++)
        {
            po[c] = (int16_t)(pa[c] + (((pb[c] - pa[c]) * t) >> 15));
        }
    }

    free(data->samples);
    data->samples = out;
    data->frames = frames;
    data->rate = rate;

    return 0;
}
