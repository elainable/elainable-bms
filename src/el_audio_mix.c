#include "el_audio.h"
#include "el_lib_math.h"

void el_audio_mix_voice(struct el_audio_voice *v, int64_t now, int32_t *mix, unsigned long period, unsigned int channels)
{
    const struct el_audio_data *d = v->data;

    if (v->start >= now + (int64_t)period)
    {
        return;
    }

    unsigned long offset = v->start > now ? (unsigned long)(v->start - now) : 0;

    for (unsigned long f = offset; f < period && v->pos < d->frames; f++, v->pos++)
    {
        for (unsigned int c = 0; c < channels; c++)
        {
            mix[f * channels + c] += d->samples[v->pos * d->channels + c % d->channels];
        }
    }
}

void el_audio_mix_float(int32_t *mix, const float *in, unsigned long n)
{
    for (unsigned long i = 0; i < n; i++)
    {
        mix[i] += (int32_t)(in[i] * 32767.0f);
    }
}

void el_audio_mix_clamp(const int32_t *mix, int16_t *out, unsigned long n)
{
    for (unsigned long i = 0; i < n; i++)
    {
        out[i] = (int16_t)el_lib_math_clamp(mix[i], -32768, 32767);
    }
}

void el_audio_mix_gain(int16_t *out, unsigned long n, int gain)
{
    if (gain == 65536)
    {
        return;
    }

    for (unsigned long i = 0; i < n; i++)
    {
        int64_t v = (int64_t)out[i] * gain >> 16;

        out[i] = (int16_t)el_lib_math_clamp(v, -32768, 32767);
    }
}
