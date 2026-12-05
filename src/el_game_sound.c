// made by Claude

#include "el_game_sound.h"
#include "el_atd.h"
#include "el_debug.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *exts[] = { ".wav", ".ogg", ".flac" };

static int sound_path(char *out, size_t size, const char *dir, const char *name)
{
    char base[512];

    snprintf(out, size, "%s/%s", dir, name);
    if (!access(out, R_OK))
    {
        return 0;
    }

    snprintf(base, sizeof(base), "%s", name);
    char *dot = strrchr(base, '.');
    if (dot)
    {
        *dot = '\0';
    }

    for (size_t i = 0; i < sizeof(exts) / sizeof(*exts); i++)
    {
        snprintf(out, size, "%s/%s%s", dir, base, exts[i]);
        if (!access(out, R_OK))
        {
            return 0;
        }
    }

    return 1;
}

static struct el_audio_data *sound_load(const char *dir, const char *name, int rate)
{
    char path[1024];
    struct el_audio_data *d = calloc(1, sizeof(*d));

    if (!d)
    {
        return NULL;
    }

    if (sound_path(path, sizeof(path), dir, name) || el_atd_init(path, d) || el_audio_resample(d, rate))
    {
        free(d->samples);
        free(d);
        return NULL;
    }

    return d;
}

int el_game_sound_init(struct el_game_sound *out, const struct el_bms *bms, const char *bms_path, int rate)
{
    char dir[512];
    int loaded = 0;
    int missing = 0;

    memset(out, 0, sizeof(*out));

    snprintf(dir, sizeof(dir), "%s", bms_path);
    char *slash = strrchr(dir, '/');
    if (slash)
    {
        *slash = '\0';
    }
    else
    {
        snprintf(dir, sizeof(dir), ".");
    }

    for (int i = 1; i < EL_BMS_ID_MAX; i++)
    {
        if (!bms->wav[i])
        {
            continue;
        }

        out->wav[i] = sound_load(dir, bms->wav[i], rate);

        if (out->wav[i])
        {
            loaded++;
        }
        else
        {
            missing++;
        }
    }

    debug_info("sound: %d loaded, %d missing", loaded, missing);

    return 0;
}

void el_game_sound_free(struct el_game_sound *sound)
{
    for (int i = 0; i < EL_BMS_ID_MAX; i++)
    {
        if (sound->wav[i])
        {
            free(sound->wav[i]->samples);
            free(sound->wav[i]);
            sound->wav[i] = NULL;
        }
    }
}
