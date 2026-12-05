#include "el_audio.h"
#include "el_sound.h"
#include "el_linux.h"
#include "el_debug.h"
#include <stdatomic.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>

#define VOICE_MAX 256

static struct el_sound_chunk chunk;
static _Atomic int running;
static _Atomic int64_t now_frame;
static pthread_t worker;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static struct el_audio_voice pending[VOICE_MAX];
static int pending_count;

static struct el_audio_voice voices[VOICE_MAX];
static int voice_count;

static int32_t *mix;
static int16_t *out;
static float *apps;

static void take_pending(void)
{
    if (pthread_mutex_trylock(&lock))
    {
        return;
    }

    for (int i = 0; i < pending_count && voice_count < VOICE_MAX; i++)
    {
        voices[voice_count++] = pending[i];
    }
    pending_count = 0;

    pthread_mutex_unlock(&lock);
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

static void *worker_run(void *arg)
{
    (void)arg;

    unsigned long n = chunk.period * chunk.channels;
    struct el_audio_data data = {
        .samples = out,
        .frames = chunk.period,
        .channels = chunk.channels,
        .rate = chunk.rate,
    };

    while (atomic_load(&running))
    {
        int64_t now = atomic_load(&now_frame);

        take_pending();

        memset(mix, 0, n * sizeof(int32_t));
        voices_mix(now);
        el_audio_mix_float(mix, apps, el_linux_pipewire_read(apps, n));
        el_audio_mix_clamp(mix, out, n);
        el_linux_pipewire_write(out, n);
        el_audio_mix_gain(out, n, el_linux_pipewire_gain());

        el_sound_write(&data);

        atomic_store(&now_frame, now + (int64_t)chunk.period);
    }

    return NULL;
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

    if (el_linux_sound_alsa_active() && el_linux_pipewire_open(chunk.rate, chunk.channels))
    {
        debug_warn("scheduler: failed open pipewire sink");
    }

    return 0;
}

int el_audio_schedule_play(void)
{
    if (atomic_exchange(&running, 1))
    {
        return 1;
    }

    atomic_store(&now_frame, 0);

    return pthread_create(&worker, NULL, worker_run, NULL) != 0;
}

int el_audio_schedule_push(const struct el_audio_data *data, int64_t start)
{
    if (!data || data->rate != (int)chunk.rate)
    {
        return 1;
    }

    pthread_mutex_lock(&lock);

    int full = pending_count >= VOICE_MAX;
    if (!full)
    {
        pending[pending_count++] = (struct el_audio_voice){ data, start, 0 };
    }

    pthread_mutex_unlock(&lock);

    return full;
}

int64_t el_audio_schedule_now(void)
{
    return atomic_load(&now_frame);
}

void el_audio_scheduler_free(void)
{
    el_linux_pipewire_close();

    if (atomic_exchange(&running, 0))
    {
        pthread_join(worker, NULL);
    }

    el_sound_close();

    buffers_free();
    voice_count = 0;
    pending_count = 0;
}
