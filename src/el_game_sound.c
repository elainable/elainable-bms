// made by Claude

#define _DEFAULT_SOURCE

#include "el_game_sound.h"
#include "el_game_text.h"
#include "el_atd.h"
#include "el_debug.h"
#include "el_lib_arr.h"
#include "el_lib_vec.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define WINDOW_SEC 3
#define VOLUME_FULL 100

struct cache_entry {
    char                    *name;
    struct el_sys_audio_data    *data;
};

static EL_LIB_VEC(struct cache_entry) cache;
static char cache_dir[512];
static struct el_lib_async_mutex cache_lock = EL_LIB_ASYNC_MUTEX_INIT;
static struct el_game_sound *current;
static int volume = VOLUME_FULL;
static int cache_volume = VOLUME_FULL;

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

    char converted[512];

    snprintf(converted, sizeof(converted), "%s", name);
    el_game_text_utf8(converted, sizeof(converted));

    return strcmp(converted, name) ? sound_path(out, size, dir, converted) : 1;
}

static struct el_sys_audio_data *sound_load(const char *dir, const char *name, int rate)
{
    char path[1024];
    struct el_sys_audio_data *d = calloc(1, sizeof(*d));

    if (!d)
    {
        return NULL;
    }

    if (sound_path(path, sizeof(path), dir, name) || el_atd_init(path, d) || el_sys_audio_resample(d, rate))
    {
        free(d->samples);
        free(d);
        return NULL;
    }

    if (volume != VOLUME_FULL)
    {
        for (sf_count_t i = 0; i < d->frames * d->channels; i++)
        {
            d->samples[i] = (int16_t)(d->samples[i] * volume / VOLUME_FULL);
        }
    }

    return d;
}

static void cache_clear(void)
{
    for (size_t i = 0; i < cache.len; i++)
    {
        if (cache.ptr[i].data)
        {
            free(cache.ptr[i].data->samples);
            free(cache.ptr[i].data);
        }

        free(cache.ptr[i].name);
    }

    el_lib_vec_clear(&cache);
    cache_dir[0] = '\0';
}

static int cache_find(const char *name, struct el_sys_audio_data **out)
{
    int found = 0;

    el_lib_async_mutex_lock(&cache_lock);

    for (size_t i = 0; i < cache.len && !found; i++)
    {
        if (!strcmp(cache.ptr[i].name, name))
        {
            *out = cache.ptr[i].data;
            found = 1;
        }
    }

    el_lib_async_mutex_unlock(&cache_lock);

    return found;
}

static void cache_add(const char *name, struct el_sys_audio_data *data)
{
    struct cache_entry entry = { .name = strdup(name), .data = data };

    el_lib_async_mutex_lock(&cache_lock);
    el_lib_vec_push(&cache, entry);
    el_lib_async_mutex_unlock(&cache_lock);
}

static void load_one(int index, void *arg)
{
    struct el_game_sound *s = arg;
    int id = s->order[index];
    const char *name = s->bms->wav[id];
    struct el_sys_audio_data *data = NULL;

    if (el_lib_async_atomic_get(&s->cancel))
    {
        return;
    }

    if (!cache_find(name, &data))
    {
        data = sound_load(s->dir, name, s->rate);
        cache_add(name, data);
    }

    s->wav[id] = data;
    el_lib_async_atomic_set(&s->ready[id], 1);
    el_lib_async_atomic_add(&s->loaded, 1);
}

static int load_run(void *arg)
{
    struct el_game_sound *s = arg;
    int workers = el_lib_async_cores() - 1;

    el_lib_async_for_n(s->count, workers, load_one, s);
    debug_info("sound: %d of %d loaded (%d threads, cache %zu)", el_lib_async_atomic_get(&s->loaded), s->count, workers, cache.len);

    return 0;
}

static void order_build(struct el_game_sound *s, const struct el_bms *bms)
{
    static int64_t first[EL_BMS_ID_MAX];

    for (int i = 0; i < EL_BMS_ID_MAX; i++)
    {
        first[i] = INT64_MAX;
    }

    for (size_t i = 0; i < bms->notes.len; i++)
    {
        const struct el_bms_note *n = &bms->notes.ptr[i];
        first[n->wav] = n->frame < first[n->wav] ? n->frame : first[n->wav];
    }

    for (size_t i = 0; i < bms->bgm.len; i++)
    {
        const struct el_bms_note *n = &bms->bgm.ptr[i];
        first[n->wav] = n->frame < first[n->wav] ? n->frame : first[n->wav];
    }

    s->count = 0;

    for (int id = 1; id < EL_BMS_ID_MAX; id++)
    {
        if (bms->wav[id] && first[id] != INT64_MAX)
        {
            int j = s->count++;

            while (j > 0 && first[s->order[j - 1]] > first[id])
            {
                s->order[j] = s->order[j - 1];
                j--;
            }

            s->order[j] = id;
        }
    }

    s->window = 0;

    while (s->window < s->count && first[s->order[s->window]] < (int64_t)s->rate * WINDOW_SEC)
    {
        s->window++;
    }
}

int el_game_sound_start(struct el_game_sound *sound, const struct el_bms *bms, const char *bms_path, int rate)
{
    memset(sound, 0, sizeof(*sound));
    sound->bms = bms;
    sound->rate = rate;

    snprintf(sound->dir, sizeof(sound->dir), "%s", bms_path);
    char *slash = strrchr(sound->dir, '/');
    if (slash)
    {
        *slash = '\0';
    }
    else
    {
        snprintf(sound->dir, sizeof(sound->dir), ".");
    }

    if (strcmp(cache_dir, sound->dir) || cache_volume != volume)
    {
        cache_clear();
        snprintf(cache_dir, sizeof(cache_dir), "%s", sound->dir);
        cache_volume = volume;
    }

    order_build(sound, bms);
    current = sound;

    if (el_lib_async_start(&sound->task, load_run, sound))
    {
        return 1;
    }

    sound->running = 1;

    return 0;
}

int el_game_sound_ready(struct el_game_sound *sound)
{
    for (int i = 0; i < sound->window; i++)
    {
        if (!el_lib_async_atomic_get(&sound->ready[sound->order[i]]))
        {
            return 0;
        }
    }

    return 1;
}

int el_game_sound_done(struct el_game_sound *sound)
{
    return el_lib_async_atomic_get(&sound->loaded) >= sound->count;
}

struct el_sys_audio_data *el_game_sound_get(struct el_game_sound *sound, int id)
{
    if (id <= 0 || id >= EL_BMS_ID_MAX || !el_lib_async_atomic_get(&sound->ready[id]))
    {
        return NULL;
    }

    return sound->wav[id];
}

void el_game_sound_free(struct el_game_sound *sound)
{
    el_lib_async_atomic_set(&sound->cancel, 1);

    if (sound->running)
    {
        el_lib_async_wait(&sound->task);
        sound->running = 0;
    }

    if (current == sound)
    {
        current = NULL;
    }

    memset(sound->wav, 0, sizeof(sound->wav));
}

float el_game_sound_progress(void)
{
    struct el_game_sound *s = current;
    int done = 0;

    if (!s || !s->window)
    {
        return s ? 1 : 0;
    }

    for (int i = 0; i < s->window; i++)
    {
        done += el_lib_async_atomic_get(&s->ready[s->order[i]]);
    }

    return (float)done / s->window;
}

void el_game_sound_cache_free(void)
{
    el_lib_async_mutex_lock(&cache_lock);
    cache_clear();
    el_lib_vec_free(&cache);
    el_lib_async_mutex_unlock(&cache_lock);
}

void el_game_sound_volume(int percent)
{
    volume = percent < 0 ? 0 : percent > VOLUME_FULL ? VOLUME_FULL : percent;
}
