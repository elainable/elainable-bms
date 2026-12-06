// made by Claude

#include "el_game_sfx.h"
#include "el_atd.h"
#include "el_system_audio.h"
#include "el_debug.h"
#include "el_game_skin.h"
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265f
#define MOVE_GAP_MS 25
#define SFX_MAX_SEC 3

static struct el_sys_audio_data *sounds[EL_GAME_SFX_COUNT];
static struct el_sys_audio_data **retired;
static int retired_count;
static int sfx_rate;
static int64_t last_move;
static int game_volume = 100;
static int gain;

static float wave(float x)
{
    float y;

    x -= (float)(int)(x / (2 * PI)) * 2 * PI;
    x = x > PI ? x - 2 * PI : x < -PI ? x + 2 * PI : x;
    y = 4 / PI * x - 4 / (PI * PI) * x * (x < 0 ? -x : x);

    return 0.225f * (y * (y < 0 ? -y : y) - y) + y;
}

static struct el_sys_audio_data *data_new(float seconds)
{
    struct el_sys_audio_data *d = calloc(1, sizeof(*d));

    if (!d)
    {
        return NULL;
    }

    d->rate = sfx_rate;
    d->channels = 2;
    d->frames = (sf_count_t)(seconds * sfx_rate);
    d->samples = calloc((size_t)d->frames * 2, sizeof(*d->samples));

    if (!d->samples)
    {
        free(d);
        return NULL;
    }

    return d;
}

static void data_free(struct el_sys_audio_data *d)
{
    if (d)
    {
        free(d->samples);
        free(d);
    }
}

static void tone(struct el_sys_audio_data *d, float start, float length, float f0, float f1, float amp, float decay)
{
    sf_count_t from = (sf_count_t)(start * d->rate);
    sf_count_t count = (sf_count_t)(length * d->rate);
    float phase = 0;
    float env = 1;
    float k = 1 - decay / d->rate;

    for (sf_count_t i = 0; i < count && from + i < d->frames; i++)
    {
        float t = (float)i / (float)count;
        float f = f0 + (f1 - f0) * t;
        float ramp = d->rate / 500.0f;
        float attack = (float)i < ramp ? (float)i / ramp : 1;
        float v = (wave(phase) + 0.25f * wave(phase * 2)) * amp * env * attack;
        int16_t *s = &d->samples[(from + i) * 2];
        int mixed;

        phase += 2 * PI * f / d->rate;
        phase = phase > 2 * PI ? phase - 2 * PI : phase;
        env *= k;

        for (int c = 0; c < 2; c++)
        {
            mixed = s[c] + (int)(v * 32767);
            s[c] = (int16_t)(mixed > 32767 ? 32767 : mixed < -32768 ? -32768 : mixed);
        }
    }
}

static struct el_sys_audio_data *synth(int id)
{
    struct el_sys_audio_data *d = NULL;

    switch (id)
    {
    case EL_GAME_SFX_MOVE:
        if ((d = data_new(0.045f)))
        {
            tone(d, 0, 0.045f, 1900, 1700, 0.22f, 120);
        }
        break;
    case EL_GAME_SFX_GAUGE:
        if ((d = data_new(0.11f)))
        {
            tone(d, 0, 0.05f, 880, 880, 0.2f, 40);
            tone(d, 0.05f, 0.06f, 1320, 1320, 0.2f, 40);
        }
        break;
    case EL_GAME_SFX_START:
        if ((d = data_new(0.42f)))
        {
            tone(d, 0, 0.18f, 660, 660, 0.2f, 14);
            tone(d, 0.07f, 0.2f, 880, 880, 0.2f, 12);
            tone(d, 0.14f, 0.28f, 1320, 1320, 0.22f, 9);
            tone(d, 0.14f, 0.28f, 1980, 1980, 0.06f, 9);
        }
        break;
    case EL_GAME_SFX_SETTINGS:
        if ((d = data_new(0.09f)))
        {
            tone(d, 0, 0.09f, 480, 860, 0.24f, 30);
        }
        break;
    }

    return d;
}

static struct el_sys_audio_data *load(int file)
{
    const struct el_game_skin *skin = el_game_skin_get();
    const char *path = skin->files[file];
    struct el_sys_audio_data *d;

    if (!path[0] || !el_game_skin_file_ok(file, path) || !(d = calloc(1, sizeof(*d))))
    {
        return NULL;
    }

    if (el_atd_init(path, d) || el_sys_audio_resample(d, sfx_rate))
    {
        debug_warn("sfx: can not load %s", path);
        data_free(d);
        return NULL;
    }

    if (d->frames > (sf_count_t)sfx_rate * SFX_MAX_SEC)
    {
        sf_count_t keep = (sf_count_t)sfx_rate * SFX_MAX_SEC;
        sf_count_t fade = sfx_rate / 20;

        for (sf_count_t i = 0; i < fade; i++)
        {
            for (int c = 0; c < d->channels; c++)
            {
                int16_t *v = &d->samples[(keep - fade + i) * d->channels + c];

                *v = (int16_t)(*v * (fade - i) / fade);
            }
        }

        d->frames = keep;
    }

    return d;
}

static void volume(struct el_sys_audio_data *d, int percent)
{
    for (sf_count_t i = 0; d && i < d->frames * d->channels; i++)
    {
        d->samples[i] = (int16_t)(d->samples[i] * percent / 100);
    }
}

static void retire(struct el_sys_audio_data *d)
{
    struct el_sys_audio_data **grown;

    if (!d)
    {
        return;
    }

    grown = realloc(retired, (size_t)(retired_count + 1) * sizeof(*retired));

    if (!grown)
    {
        return;
    }

    retired = grown;
    retired[retired_count++] = d;
}

void el_game_sfx_apply(void)
{
    static const int files[EL_GAME_SFX_COUNT] = {
        EL_GAME_SKIN_FILE_SOUND_MOVE, EL_GAME_SKIN_FILE_SOUND_GAUGE, EL_GAME_SKIN_FILE_SOUND_START, EL_GAME_SKIN_FILE_SOUND_SETTINGS,
    };

    if (!sfx_rate)
    {
        return;
    }

    gain = el_game_skin_get()->sound_volume * game_volume / 100;

    for (int i = 0; i < EL_GAME_SFX_COUNT; i++)
    {
        struct el_sys_audio_data *d = load(files[i]);

        d = d ? d : synth(i);
        volume(d, gain);
        retire(sounds[i]);
        sounds[i] = d;
    }
}

void el_game_sfx_volume(int percent)
{
    game_volume = percent < 0 ? 0 : percent > 100 ? 100 : percent;
}

void el_game_sfx_init(int rate)
{
    sfx_rate = rate;
    el_game_sfx_apply();
}

void el_game_sfx_play(int id)
{
    int64_t now;

    if (!sfx_rate || id < 0 || id >= EL_GAME_SFX_COUNT || !sounds[id] || gain <= 0)
    {
        return;
    }

    now = el_sys_audio_schedule_now();

    if (id == EL_GAME_SFX_MOVE)
    {
        if (now - last_move < (int64_t)sfx_rate * MOVE_GAP_MS / 1000)
        {
            return;
        }

        last_move = now;
    }

    el_sys_audio_schedule_push(sounds[id], now);
}

void el_game_sfx_free(void)
{
    for (int i = 0; i < EL_GAME_SFX_COUNT; i++)
    {
        data_free(sounds[i]);
        sounds[i] = NULL;
    }

    for (int i = 0; i < retired_count; i++)
    {
        data_free(retired[i]);
    }

    free(retired);
    retired = NULL;
    retired_count = 0;
    sfx_rate = 0;
}
