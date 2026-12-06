#include "el_system_audio.h"
#include "el_lib_math.h"

void el_sys_audio_mix_voice(struct el_sys_audio_voice *v, int64_t now, int32_t *mix, unsigned long period, unsigned int channels)
{
    const struct el_sys_audio_data *d = v->data;

    if (v->start >= now + (int64_t)period || v->pos >= d->frames)
    {
        return;
    }

    unsigned long offset = v->start > now ? (unsigned long)(v->start - now) : 0;
    unsigned long count = period - offset;
    sf_count_t left = d->frames - v->pos;

    if ((sf_count_t)count > left)
    {
        count = (unsigned long)left;
    }

    int32_t *dst = mix + offset * channels;
    const int16_t *src = d->samples + v->pos * d->channels;

    if ((unsigned int)d->channels == channels)
    {
        unsigned long n = count * channels;

        for (unsigned long i = 0; i < n; i++)
        {
            dst[i] += src[i];
        }
    }
    else if (d->channels == 1)
    {
        for (unsigned long f = 0; f < count; f++, dst += channels)
        {
            for (unsigned int c = 0; c < channels; c++)
            {
                dst[c] += src[f];
            }
        }
    }
    else
    {
        for (unsigned long f = 0; f < count; f++, dst += channels, src += d->channels)
        {
            for (unsigned int c = 0; c < channels; c++)
            {
                dst[c] += src[c % d->channels];
            }
        }
    }

    v->pos += count;
}

void el_sys_audio_mix_float(int32_t *mix, const float *in, unsigned long n)
{
    for (unsigned long i = 0; i < n; i++)
    {
        mix[i] += (int32_t)(in[i] * 32767.0f);
    }
}

void el_sys_audio_mix_clamp(const int32_t *mix, int16_t *out, unsigned long n)
{
    for (unsigned long i = 0; i < n; i++)
    {
        out[i] = (int16_t)el_lib_math_clamp(mix[i], -32768, 32767);
    }
}

void el_sys_audio_mix_gain(int16_t *out, unsigned long n, int gain)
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
