#define _DEFAULT_SOURCE

#include "el_audio.h"
#include "el_sound.h"
#include "el_linux_sound.h"
#include "el_lib_async.h"
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#define VOICE_MAX 256
#define CLEAR_WAIT_US 1000
#define CLEAR_WAIT_MAX 200

static struct el_sound_chunk chunk;
static el_lib_async_atomic running;
static el_lib_async_atomic clear_request;
static el_lib_async_atomic64 now_frame;
static struct el_lib_async worker;
static struct el_lib_async_mutex lock = EL_LIB_ASYNC_MUTEX_INIT;

static struct el_audio_voice pending[VOICE_MAX];
static int pending_count;

static struct el_audio_voice voices[VOICE_MAX];
static int voice_count;

static int32_t *mix;
static int16_t *out;
static float *apps;

static void take_pending(void)
{
    if (!el_lib_async_mutex_try(&lock))
    {
        return;
    }

    for (int i = 0; i < pending_count && voice_count < VOICE_MAX; i++)
    {
        voices[voice_count++] = pending[i];
    }
    pending_count = 0;

    el_lib_async_mutex_unlock(&lock);
}

static void voices_mix(int64_t now)
{
    for (int i = 0; i < voice_count; i++)
    {
        el_audio_mix_voice(&voices[i], now, mix, chunk.period, chunk.channels);

        if (voices[i].pos >= voices[i].data->frames)
        {
            voices[i--] = voices[--voice_count];
        }
    }
}

static void buffers_free(void)
{
    free(mix);
    free(out);
    free(apps);
    mix = NULL;
    out = NULL;
    apps = NULL;
}

static int worker_run(void *arg)
{
    (void)arg;

    unsigned long n = chunk.period * chunk.channels;
    struct el_audio_data data = {
        .samples = out,
        .frames = chunk.period,
        .channels = chunk.channels,
        .rate = chunk.rate,
    };

    while (el_lib_async_atomic_get(&running))
    {
        int64_t now = el_lib_async_atomic64_get(&now_frame);

        if (el_lib_async_atomic_get(&clear_request))
        {
            voice_count = 0;
            el_lib_async_atomic_set(&clear_request, 0);
        }

        take_pending();

        memset(mix, 0, n * sizeof(int32_t));
        voices_mix(now);
        el_audio_mix_float(mix, apps, el_linux_pipewire_read(apps, n));
        el_audio_mix_clamp(mix, out, n);
        el_linux_pipewire_write(out, n);
        el_audio_mix_gain(out, n, el_linux_pipewire_gain());

        el_sound_write(&data);

        el_lib_async_atomic64_set(&now_frame, now + (int64_t)chunk.period);
    }

    return 0;
}

int el_audio_scheduler_init(struct el_sound_chunk *c)
{
    if (el_sound_open(c))
    {
        return 1;
    }

    chunk = *c;
    mix = calloc(chunk.period * chunk.channels, sizeof(int32_t));
    out = calloc(chunk.period * chunk.channels, sizeof(int16_t));
    apps = calloc(chunk.period * chunk.channels, sizeof(float));

    if (!mix || !out || !apps)
    {
        return 1;
    }

    return 0;
}

int el_audio_schedule_play(void)
{
    if (el_lib_async_atomic_swap(&running, 1))
    {
        return 1;
    }

    el_lib_async_atomic64_set(&now_frame, 0);

    if (el_lib_async_start(&worker, worker_run, NULL))
    {
        el_lib_async_atomic_set(&running, 0);
        return 1;
    }

    return 0;
}

int el_audio_schedule_push(const struct el_audio_data *data, int64_t start)
{
    if (!data || data->rate != (int)chunk.rate)
    {
        return 1;
    }

    el_lib_async_mutex_lock(&lock);

    int full = pending_count >= VOICE_MAX;
    if (!full)
    {
        pending[pending_count++] = (struct el_audio_voice){ data, start, 0 };
    }

    el_lib_async_mutex_unlock(&lock);

    return full;
}

void el_audio_schedule_clear(void)
{
    for (int round = 0; round < 2; round++)
    {
        el_lib_async_mutex_lock(&lock);
        pending_count = 0;
        el_lib_async_mutex_unlock(&lock);

        if (!el_lib_async_atomic_get(&running))
        {
            voice_count = 0;
            continue;
        }

        el_lib_async_atomic_set(&clear_request, 1);

        for (int i = 0; i < CLEAR_WAIT_MAX && el_lib_async_atomic_get(&clear_request); i++)
        {
            usleep(CLEAR_WAIT_US);
        }
    }
}

int64_t el_audio_schedule_now(void)
{
    return el_lib_async_atomic64_get(&now_frame);
}

void el_audio_scheduler_free(void)
{

    if (el_lib_async_atomic_swap(&running, 0))
    {
        el_lib_async_wait(&worker);
    }

    el_sound_close();

    buffers_free();
    voice_count = 0;
    pending_count = 0;
}
