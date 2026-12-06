#ifndef EL_AUDIO_H
#define EL_AUDIO_H

#include <sndfile.h>
#include <stdint.h>

struct el_audio_data {
    int16_t     *samples;
    sf_count_t  frames;
    int         channels;
    int         rate;
};

struct el_sound_chunk;

struct el_audio_voice {
    const struct el_audio_data  *data;
    int64_t                     start;
    sf_count_t                  pos;
};

int     el_audio_scheduler_init(struct el_sound_chunk *chunk);
void    el_audio_scheduler_free(void);
int     el_audio_schedule_play(void);
int     el_audio_schedule_push(const struct el_audio_data *data, int64_t start);
int64_t el_audio_schedule_now(void);
void    el_audio_schedule_clear(void);

void    el_audio_mix_voice(struct el_audio_voice *v, int64_t now, int32_t *mix, unsigned long period, unsigned int channels);
void    el_audio_mix_float(int32_t *mix, const float *in, unsigned long n);
void    el_audio_mix_clamp(const int32_t *mix, int16_t *out, unsigned long n);
void    el_audio_mix_gain(int16_t *out, unsigned long n, int gain);

int     el_audio_resample(struct el_audio_data *data, int rate);

#endif
