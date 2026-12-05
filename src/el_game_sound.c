// made by Claude

#include "el_game_sound.h"
#include "el_lib_async.h"
#include "el_atd.h"
#include "el_debug.h"
#include "el_lib_arr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static el_lib_async_atomic progress_done;
static el_lib_async_atomic progress_total;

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

    for (size_t i = 0; i < el_lib_arr_len(exts); i++)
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

struct load_job {
    struct el_game_sound    *out;
    const struct el_bms     *bms;
    const char              *dir;
    int                     rate;
    el_lib_async_atomic     loaded;
    el_lib_async_atomic     missing;
};

static void load_one(int id, void *arg)
{
    struct load_job *job = arg;

    if (!id || !job->bms->wav[id])
    {
        return;
    }

    job->out->wav[id] = sound_load(job->dir, job->bms->wav[id], job->rate);
    el_lib_async_atomic_add(job->out->wav[id] ? &job->loaded : &job->missing, 1);
    el_lib_async_atomic_add(&progress_done, 1);
}

int el_game_sound_init(struct el_game_sound *out, const struct el_bms *bms, const char *bms_path, int rate)
{
    char dir[512];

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

    struct load_job job = { .out = out, .bms = bms, .dir = dir, .rate = rate };
    int total = 0;

    for (int i = 1; i < EL_BMS_ID_MAX; i++)
    {
        total += bms->wav[i] != NULL;
    }

    el_lib_async_atomic_set(&progress_done, 0);
    el_lib_async_atomic_set(&progress_total, total);

    el_lib_async_for(EL_BMS_ID_MAX, load_one, &job);

    debug_info("sound: %d loaded, %d missing (%d threads)",
               el_lib_async_atomic_get(&job.loaded), el_lib_async_atomic_get(&job.missing), el_lib_async_cores());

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

float el_game_sound_progress(void)
{
    int total = el_lib_async_atomic_get(&progress_total);

    return total ? (float)el_lib_async_atomic_get(&progress_done) / total : 0;
}
