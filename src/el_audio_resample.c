#include "el_audio.h"
#include <stdlib.h>

int el_audio_resample(struct el_audio_data *data, int rate)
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

    for (sf_count_t f = 0; f < frames; f++)
    {
        int64_t src = (int64_t)f * data->rate;
        sf_count_t i = src / rate;
        sf_count_t j = i + 1 < data->frames ? i + 1 : i;
        int64_t t = src % rate;

        for (int c = 0; c < ch; c++)
        {
            int a = data->samples[i * ch + c];
            int b = data->samples[j * ch + c];

            out[f * ch + c] = (int16_t)(a + (b - a) * t / rate);
        }
    }

    free(data->samples);
    data->samples = out;
    data->frames = frames;
    data->rate = rate;

    return 0;
}
